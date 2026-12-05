// Newer C++/WinRT projections detect standard coroutines via the library feature macro.
#include <coroutine>
#include "Session.h"
#include "Protocol.h"
#include "SoloRoom.h"
#include <windows.h>
#include <combaseapi.h>
#include <winrt/windows.foundation.h>
#include <winrt/windows.networking.sockets.h>
#include <winrt/windows.storage.h>
#include <winrt/windows.storage.streams.h>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>

namespace zelda::ap {
namespace {
using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::Networking::Sockets;
using namespace Windows::Storage::Streams;
using Clock = std::chrono::steady_clock;

struct Messages {
    std::mutex lock;
    std::deque<std::string> incoming;
    size_t bytes = 0;
    bool failed = false, writing = false;
    void fail() {
        std::lock_guard<std::mutex> guard(lock);
        failed = true;
    }
};

struct Socket {
    MessageWebSocket socket{nullptr};
    std::shared_ptr<Messages> state = std::make_shared<Messages>();
    Socket(const std::string& url) : socket() {
        socket.Control().MessageType(SocketMessageType::Utf8);
        socket.Control().MaxMessageSize(16u << 20);
        auto queue = state;
        socket.MessageReceived([queue](auto&&, const MessageWebSocketMessageReceivedEventArgs& event) {
            try {
                if (event.MessageType() != SocketMessageType::Utf8) { queue->fail(); return; }
                auto reader = event.GetDataReader();
                auto size = reader.UnconsumedBufferLength();
                if (size > (16u << 20)) { queue->fail(); return; }
                std::string data(size, '\0');
                if (size) reader.ReadBytes(array_view<uint8_t>(reinterpret_cast<uint8_t*>(data.data()),size));
                std::lock_guard<std::mutex> guard(queue->lock);
                if (queue->bytes + size > (32u << 20) || queue->incoming.size() >= 4096) { queue->failed=true; return; }
                queue->bytes += size;
                queue->incoming.push_back(std::move(data));
            } catch (...) { queue->fail(); }
        });
        socket.Closed([queue](auto&&, auto&&){ queue->fail(); });
        socket.ConnectAsync(Uri(to_hstring(url))).Completed([queue](auto&& op, AsyncStatus status) noexcept {
            try { if (status != AsyncStatus::Completed) queue->fail(); else op.GetResults(); }
            catch (...) { queue->fail(); }
        });
    }
    ~Socket() { try { socket.Close(); } catch (...) {} }
    bool write(const std::string& data) {
        auto queue = state;
        {
            std::lock_guard<std::mutex> guard(queue->lock);
            if (queue->failed || queue->writing) return false;
            queue->writing = true;
        }
        try {
            DataWriter writer(socket.OutputStream());
            writer.WriteBytes(array_view<const uint8_t>(reinterpret_cast<const uint8_t*>(data.data()),
                                                          static_cast<uint32_t>(data.size())));
            writer.StoreAsync().Completed([queue,writer](auto&& op, AsyncStatus status) noexcept {
                try {
                    if (status != AsyncStatus::Completed) { queue->fail(); return; }
                    op.GetResults();
                    writer.DetachStream();
                    std::lock_guard<std::mutex> guard(queue->lock);
                    queue->writing = false;
                } catch (...) { queue->fail(); }
            });
            return true;
        } catch (...) { queue->fail(); return false; }
    }
};
}
struct Session::Impl {
    explicit Impl(std::string game,int handling) {
        protocol.game = std::move(game);
        protocol.handling = handling;
    }
    Protocol protocol;
    bool loaded = false, enabled = false, goalSent = false, goalPending = false;
    std::unique_ptr<Socket> socket;
    std::unique_ptr<SoloRoom> soloRoom;
    Clock::time_point next{}, deadline{};
    int delay = 1;
    std::deque<std::string> outgoing;
    std::set<int64_t> checks;
    std::filesystem::path folder;
    std::string profile, status;
    bool requested = false;
    void note(const std::string& message) {
        status = message;
        OutputDebugStringA(("Zelda Archipelago: " + message + "\n").c_str());
        if (!folder.empty()) {
            std::ofstream file(folder / (profile + "-status.txt"),std::ios::trunc);
            if (file) file << message << '\n';
        }
    }
    void load() {
        loaded = true;
        profile = protocol.game == "Majora's Mask Recompiled" ? "mm" : "oot";
        folder = std::filesystem::path(winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path().c_str()) / L"Archipelago";
        auto overridePath=folder/(profile+"-solo.json");
        const bool soloOverride=std::filesystem::exists(overridePath);
        requested=soloOverride;
        std::ifstream source(soloOverride ? overridePath : folder/(profile+".json"),std::ios::binary);
        if (soloOverride && !source) throw PacketError("Could not open solo slot override");
        if (!source) return;
        auto settings = Json::parse(source);
        if (!settings.value("enabled",false)) {
            if (soloOverride) throw PacketError("Solo slot override is incomplete");
            return;
        }
        requested=true;
        protocol.url = settings.at("url").get<std::string>();
        protocol.name = settings.at("name").get<std::string>();
        protocol.expectedSeed = settings.value("expectedSeed",std::string());
        protocol.password = settings.value("password",std::string());
        if (soloOverride && protocol.url.rfind("solo://",0)!=0) throw PacketError("Invalid solo slot override");
        if (protocol.url.rfind("solo://",0)==0 && !protocol.name.empty()) {
            soloRoom=std::make_unique<SoloRoom>(folder,protocol);
            enabled=true; note("Solo room connected"); return;
        }
        if (protocol.name.empty() || (protocol.url.rfind("wss://",0) != 0 && protocol.url.rfind("ws://",0) != 0)) {
            throw PacketError("Set a room URL and slot login in the hub");
        }
        // Reuse the connection UUID for the lifetime of this game installation.
        auto uuidFile = folder / (profile + "-uuid.txt");
        std::ifstream stored(uuidFile);
        std::getline(stored,protocol.uuid);
        if (protocol.uuid.empty()) {
            GUID id{};
            if (FAILED(CoCreateGuid(&id))) throw PacketError("Could not create a client identity");
            wchar_t guid[40]{};
            StringFromGUID2(id,guid,40);
            protocol.uuid = winrt::to_string(winrt::hstring(guid + 1,36));
            std::ofstream persist(uuidFile);
            if (!(persist << protocol.uuid)) throw PacketError("Could not save the client identity");
        }
        enabled = true;
    }
    void reset() {
        socket.reset(); protocol.reconnect(); outgoing.clear(); checks.clear(); goalSent=false;
        next=Clock::now()+std::chrono::seconds(delay);
        delay=(std::min)(30,delay*2);
        note("Connection lost; reconnecting");
    }
    void tick() {
        if (!loaded) load();
        if (!enabled) return;
        if (soloRoom) {
            if (Clock::now()>=next) { soloRoom->refresh(protocol); next=Clock::now()+std::chrono::milliseconds(500); }
            return;
        }
        if (!socket) {
            if (Clock::now()<next) return;
            try { socket=std::make_unique<Socket>(protocol.url); }
            catch (...) { reset(); return; }
            deadline=Clock::now()+std::chrono::seconds(30);
            note("Connecting");
        }
        bool failed;
        std::deque<std::string> incoming;
        {
            std::lock_guard<std::mutex> guard(socket->state->lock);
            failed=socket->state->failed;
            socket->state->bytes=0;
            incoming.swap(socket->state->incoming);
        }
        if (failed || (!protocol.ready && Clock::now()>deadline)) { reset(); return; }
        for (const auto& raw : incoming) {
            auto packets=Json::parse(raw);
            if (!packets.is_array()) throw PacketError("Invalid room message");
            for (const auto& p : packets) {
                bool before=protocol.ready;
                auto reply=protocol.accept(p);
                if (!reply.empty()) outgoing.push_back(reply.dump());
                if (!before && protocol.ready) { delay=1; note("Connected"); }
            }
        }
        if (!checks.empty()) {
            outgoing.push_back(Json::array({Json{{"cmd","LocationChecks"},{"locations",checks}}}).dump());
            checks.clear();
        }
        if (protocol.ready && goalPending && !goalSent) {
            outgoing.push_back(Json::array({Json{{"cmd","StatusUpdate"},{"status",30}}}).dump());
            goalSent=true;
        }
        if (!outgoing.empty() && socket->write(outgoing.front())) outgoing.pop_front();
    }
};
Session::Session(std::string game,int handling) : impl(std::make_unique<Impl>(std::move(game),handling)) {}
Session::~Session()=default;
void Session::poll() {
    try { impl->tick(); }
    catch (const std::exception& e) {
        impl->enabled=false; impl->socket.reset(); impl->protocol.reconnect(); impl->note(e.what());
    } catch (...) {
        impl->enabled=false; impl->socket.reset(); impl->protocol.reconnect(); impl->note("Native connection failed");
    }
}
bool Session::enabled() const { return impl->requested; }
const std::string& Session::status() const { return impl->status; }
bool Session::ready() const { return impl->protocol.ready; }
const std::string& Session::binding() const { return impl->protocol.binding; }
std::string Session::bindingDigest() const { return solo::sha256(impl->protocol.binding); }
const Json& Session::slotData() const { return impl->protocol.options; }
const std::set<int64_t>& Session::locations() const { return impl->protocol.locations; }
const Json* Session::item(size_t cursor) const { const auto& history=impl->protocol.items; return ready() && cursor<history.size() ? &history[cursor] : nullptr; }
void Session::check(int64_t id) {
    auto& p=impl->protocol;
    if (!ready() || !p.locations.count(id) || p.confirmed.count(id)) return;
    if (impl->soloRoom) {
        try { impl->soloRoom->commit(p,id); }
        catch (const std::exception& e) { impl->enabled=false; p.reconnect(); impl->note(e.what()); }
        return;
    }
    if (p.reported.insert(id).second) impl->checks.insert(id);
}
void Session::goal() {
    if (!ready()) return;
    if (impl->soloRoom) {
        try { impl->soloRoom->commit(impl->protocol,0,true); }
        catch (const std::exception& e) { impl->enabled=false; impl->protocol.reconnect(); impl->note(e.what()); }
    } else impl->goalPending=true;
}
}
