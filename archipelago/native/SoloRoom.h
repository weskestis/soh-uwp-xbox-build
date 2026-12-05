// A room is immutable generated placement data. All slots of team 0 share a
// single ordered commit log, so a check and its remote delivery are indivisible.
#pragma once
#include "Protocol.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <thread>
#include <utility>
#ifdef _WIN32
#include <windows.h>
#include <winrt/windows.security.cryptography.h>
#include <winrt/windows.security.cryptography.core.h>
#include <winrt/windows.storage.streams.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <openssl/sha.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace zelda::ap {
namespace solo {
namespace fs = std::filesystem;
inline std::string readFile(const fs::path& path, size_t limit) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw PacketError("Cannot open solo room or progress file");
    const auto length = file.tellg();
    if (length < 0 || static_cast<uint64_t>(length) > limit) throw PacketError("Solo file exceeds supported size");
    std::string bytes(static_cast<size_t>(length), '\0');
    file.seekg(0);
    if (!file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) throw PacketError("Incomplete solo file");
    return bytes;
}
inline std::string sha256(const std::string& bytes) {
#ifdef _WIN32
    using namespace winrt::Windows::Security::Cryptography;
    auto hash = Core::HashAlgorithmProvider::OpenAlgorithm(Core::HashAlgorithmNames::Sha256());
    auto data = reinterpret_cast<const uint8_t*>(bytes.data());
    auto buffer = CryptographicBuffer::CreateFromByteArray(winrt::array_view<const uint8_t>(data,data+bytes.size()));
    auto hex=winrt::to_string(CryptographicBuffer::EncodeToHexString(hash.HashData(buffer)));
    for (auto& c:hex) if (c>='A' && c<='F') c=static_cast<char>(c+('a'-'A'));
    return hex;
#else
    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(bytes.data()),bytes.size(),digest);
    std::string hex;
    for (auto b : digest) { hex += "0123456789abcdef"[b>>4]; hex += "0123456789abcdef"[b&15]; }
    return hex;
#endif
}
class Exclusive {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
#else
    int fd = -1;
#endif
public:
    explicit Exclusive(const fs::path& file) {
#ifdef _WIN32
        for (int retry=0; retry<120; ++retry) {
            handle=CreateFile2(file.c_str(),GENERIC_READ|GENERIC_WRITE,0,OPEN_ALWAYS,nullptr);
            if (handle!=INVALID_HANDLE_VALUE) return;
            const auto reason=GetLastError();
            if (reason!=ERROR_SHARING_VIOLATION && reason!=ERROR_LOCK_VIOLATION) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
#else
        fd=::open(file.c_str(),O_CREAT|O_RDWR|O_CLOEXEC,0600);
        if (fd>=0) {
            int result;
            do { result=::flock(fd,LOCK_EX); } while (result<0 && errno==EINTR);
            if (result==0) return;
            ::close(fd);
        }
#endif
        throw PacketError("Cannot lock solo progress");
    }
    ~Exclusive() {
#ifdef _WIN32
        CloseHandle(handle);
#else
        ::close(fd);
#endif
    }
    Exclusive(const Exclusive&)=delete;
    Exclusive& operator=(const Exclusive&)=delete;
};
inline void replaceAtomically(const fs::path& path, const std::string& bytes) {
    auto stage=path; stage += ".writing";
#ifdef _WIN32
    HANDLE h=CreateFile2(stage.c_str(),GENERIC_WRITE,0,CREATE_ALWAYS,nullptr);
    if (h==INVALID_HANDLE_VALUE) throw PacketError("Cannot create staged solo progress");
    DWORD n=0;
    bool good=WriteFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr) &&
        n==bytes.size() && FlushFileBuffers(h);
    good=CloseHandle(h) && good;
    if (!good || !MoveFileExW(stage.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw PacketError("Could not commit solo progress");
#else
    const int fd=::open(stage.c_str(),O_CREAT|O_TRUNC|O_WRONLY|O_CLOEXEC,0600);
    if (fd<0) throw PacketError("Cannot create staged solo progress");
    size_t used=0;
    while (used<bytes.size()) {
        auto written=::write(fd,bytes.data()+used,bytes.size()-used);
        if (written<0 && errno==EINTR) continue;
        if (written<=0) break;
        used+=static_cast<size_t>(written);
    }
    bool good=used==bytes.size() && ::fsync(fd)==0;
    good=(::close(fd)==0) && good;
    if (!good || ::rename(stage.c_str(),path.c_str())!=0) throw PacketError("Could not commit solo progress");
    const int dir=::open(path.parent_path().c_str(),O_DIRECTORY|O_RDONLY|O_CLOEXEC);
    if (dir<0) throw PacketError("Cannot confirm solo progress directory");
    good=::fsync(dir)==0; ::close(dir);
    if (!good) throw PacketError("Cannot confirm solo progress commit");
#endif
}
inline int64_t keyNumber(const std::string& key) {
    const auto n=std::stoll(key);
    if (key!=std::to_string(n)) throw PacketError("Invalid slot or location key in solo plan");
    return n;
}
} // namespace solo

class SoloRoom {
    using Location=std::pair<int64_t,int64_t>; // source slot, location ID
    struct Give {int64_t item,to,flags;};
    std::string digest;
    std::filesystem::path journal, lock;
    int64_t slot=0;
    Json slotOptions, start;
    std::set<int64_t> slots;
    std::map<Location,Give> placements;
    std::vector<Location> ordered;
    std::set<Location> checked;
    std::set<int64_t> goals;
    uintmax_t lastSize=0;

    void apply(Protocol& p,const Json& saved) {
        if (saved.at("format")!=1 || saved.at("room")!=digest || saved.at("team")!=0 ||
            !saved.at("checks").is_array() || !saved.at("goals").is_array()) throw PacketError("Wrong solo progress file");
        const auto& events=saved.at("checks");
        if (events.size()<ordered.size() || events.size()>placements.size()) throw PacketError("Solo check log length changed unexpectedly");
        Json received=Json::array(), confirms=Json::array();
        for (size_t i=0;i<events.size();++i) {
            auto& e=events[i];
            if (!e.is_array() || e.size()!=2) throw PacketError("Invalid solo check record");
            Location k{number(e[0]),number(e[1])};
            if (i<ordered.size()) {
                if (k!=ordered[i]) throw PacketError("Solo check history changed");
                continue;
            }
            auto it=placements.find(k);
            if (it==placements.end() || !checked.insert(k).second) throw PacketError("Unknown or duplicate solo check");
            ordered.push_back(k);
            if (k.first==slot) confirms.push_back(k.second);
            const Give& g=it->second;
            if (g.to==slot && (p.handling&1) && (k.first!=slot || (p.handling&2))) {
                received.push_back({{"item",g.item},{"player",k.first},{"location",k.second},{"flags",g.flags}});
            }
        }
        std::set<int64_t> nowGoals;
        for (auto& g:saved.at("goals")) {
            auto s=number(g);
            if (!slots.count(s) || !nowGoals.insert(s).second) throw PacketError("Invalid solo goal");
        }
        if (!std::includes(nowGoals.begin(),nowGoals.end(),goals.begin(),goals.end())) throw PacketError("Solo goal history changed");
        goals=std::move(nowGoals);
        if (!confirms.empty()) p.accept({{"cmd","RoomUpdate"},{"checked_locations",confirms}});
        if (!received.empty()) p.accept({{"cmd","ReceivedItems"},{"index",p.items.size()},{"items",received}});
    }
    Json loadJournal() const { return Json::parse(solo::readFile(journal,32u<<20)); }
public:
    SoloRoom(const std::filesystem::path& folder,Protocol& p) {
        digest=p.url.substr(7);
        if (p.url.rfind("solo://",0)!=0 || digest.size()!=64 || digest.find_first_not_of("0123456789abcdef")!=std::string::npos)
            throw PacketError("Invalid solo room SHA-256");
        auto dir=folder/"solo";
        auto bytes=solo::readFile(dir/(digest+".json"),64u<<20);
        if (solo::sha256(bytes)!=digest) throw PacketError("Solo room failed SHA-256 verification");
        auto plan=Json::parse(bytes);
        if (plan.at("format")!=1 || !plan.at("slots").is_object() || plan.at("seed")!=p.expectedSeed || p.expectedSeed.empty())
            throw PacketError("Solo room does not match this save's seed");
        if (!(p.handling==0 || p.handling==1 || p.handling==3 || p.handling==5 || p.handling==7))
            throw PacketError("Invalid solo items handling");
        int matches=0;
        for (auto it=plan.at("slots").begin();it!=plan.at("slots").end();++it) {
            int64_t id=solo::keyNumber(it.key());
            if (id<=0) throw PacketError("Invalid solo slot");
            slots.insert(id);
            const auto& s=it.value();
            if (s.at("login")==p.name && s.at("game")==p.game) {
                slot=id; ++matches; slotOptions=s.at("options"); start=s.at("start");
            }
            auto& locs=s.at("locations");
            if (!locs.is_object()) throw PacketError("Invalid solo placement table");
            for (auto l=locs.begin();l!=locs.end();++l) {
                auto& g=l.value();
                if (!g.is_array() || g.size()!=3 || number(g[2])<0) throw PacketError("Invalid solo placement");
                placements.emplace(Location{id,solo::keyNumber(l.key())},Give{number(g[0]),number(g[1]),number(g[2])});
            }
        }
        if (matches!=1 || !start.is_array() || !slotOptions.is_object()) throw PacketError("Solo slot login or game is incorrect");
        Json available=Json::array(), initial=Json::array();
        for (auto& [k,g]:placements) {
            if (!slots.count(g.to)) throw PacketError("Solo placement references a missing recipient");
            if (k.first==slot) available.push_back(k.second);
        }
        if (p.handling&4) for (auto& raw:start) initial.push_back({{"item",number(raw)},{"location",-2},{"player",0},{"flags",0}});
        p.accept({{"cmd","RoomInfo"},{"seed_name",p.expectedSeed}});
        p.accept({{"cmd","Connected"},{"team",0},{"slot",slot},{"checked_locations",Json::array()},
            {"missing_locations",available},{"slot_data",slotOptions}});
        if (!initial.empty()) p.accept({{"cmd","ReceivedItems"},{"index",0},{"items",initial}});
        journal=dir/(digest+".team0.progress.json");
        lock=dir/(digest+".team0.lock");
        solo::Exclusive guard(lock);
        if (!std::filesystem::exists(journal))
            solo::replaceAtomically(journal,Json{{"format",1},{"room",digest},{"team",0},{"checks",Json::array()},{"goals",Json::array()}}.dump());
        apply(p,loadJournal());
        lastSize=std::filesystem::file_size(journal);
    }
    // Size increases on every monotonic check or goal. Read the complete file
    // behind the writer lock whenever another process has published a change.
    void refresh(Protocol& p) {
        if (std::filesystem::file_size(journal)==lastSize) return;
        solo::Exclusive guard(lock);
        apply(p,loadJournal()); lastSize=std::filesystem::file_size(journal);
    }
    void commit(Protocol& p, int64_t location, bool goal=false) {
        if (goal ? goals.count(slot)!=0 : checked.count({slot,location})!=0) return;
        if (!goal && !placements.count({slot,location})) return;
        solo::Exclusive guard(lock);
        auto saved=loadJournal();
        apply(p,saved);
        if (goal ? goals.count(slot)==0 : checked.count({slot,location})==0) {
            if (goal) saved["goals"].push_back(slot); else saved["checks"].push_back({slot,location});
            solo::replaceAtomically(journal,saved.dump());
            apply(p,saved);
        }
        lastSize=std::filesystem::file_size(journal);
    }
};
} // namespace zelda::ap
