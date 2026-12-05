#include <winrt/Windows.Foundation.h>
#include "Session.h"
#include "TpSolo.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>

using Json = nlohmann::json;
static Json readJson(const std::filesystem::path& file) {
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Missing room probe input");
    return Json::parse(input);
}

static void twilightRoom(const Json& me, const std::filesystem::path& local, int step) {
    std::string url, name, password;
    tp_solo::newSave(url,name,password);
    const std::string prefix="ws://zelda-solo";
    if (url.rfind(prefix,0)!=0 || name!="Twilight") throw std::runtime_error("Dark world solo save binding failed");
    tp_solo::Transport adapter(local/"Archipelago",url.substr(prefix.size()));
    auto send=[&adapter](Json packet){adapter.send(Json::array({packet}).dump());};
    send({{"cmd","Connect"},{"name",name},{"game",me.at("game")},{"items_handling",5}});
    Json deliveries=Json::array();
    bool connected=false;
    std::string raw;
    while (adapter.poll(raw)) {
        auto packets=Json::parse(raw);
        for (const auto& packet:packets) {
            if (packet.at("cmd")=="Connected") connected=(packet.at("slot")==3);
            if (packet.at("cmd")=="ReceivedItems") {
                if (packet.at("index")!=deliveries.size()) throw std::runtime_error("Invalid TP item cursor");
                for (const auto& item:packet.at("items")) deliveries.push_back(item);
            }
        }
    }
    size_t initial=me.at("initial").get<size_t>();
    if (!connected || deliveries.size()!=initial+1 || deliveries[initial]!=me.at("expect"))
        throw std::runtime_error("TP did not receive exact generated remote item once");
    Json check={{"cmd","LocationChecks"},{"locations",Json::array({me.at("submit")})}};
    send(check); send(check);
    std::ofstream(local/("room-step-"+std::to_string(step)+".json"))
      << Json{{"step",step},{"profile",me.at("game")},{"location",me.at("submit")},
              {"binding",url},{"received",deliveries[initial]},{"ready",connected}}.dump();
}

// Each invocation runs in a fresh native AppContainer process. Checks and items
// flow exclusively through the production Session; the fixture describes only expectations.
void roomProof(int index, const std::filesystem::path& local) {
    const Json expected = readJson(local / "room-expected.json");
    std::ifstream order(local / "step.txt");
    int step=0; order >> step;
    if (step<1 || step>6) throw std::runtime_error("Unknown room probe step");
    const auto& me=expected.at(std::to_string(index));
    if (index==3) {twilightRoom(me,local,step); return;}
    zelda::ap::Session session(me.at("game").get<std::string>(), 7);
    session.poll();
    if (!session.ready() || !session.enabled() || session.status()!="Solo room connected")
        throw std::runtime_error("Native room failed to open: "+session.status());
    auto location=me.at("submit").get<int64_t>();
    if (!session.locations().count(location)) throw std::runtime_error("Missing plan location");
    const size_t initial=me.at("initial").get<size_t>();
    const Json* received=session.item(initial);
    if (step==1) {
        if (received) throw std::runtime_error("Unexpected item before cross-world check");
    } else {
        if (!received || *received!=me.at("expect")) throw std::runtime_error("Cross-world item differs from the generated plan");
        if (session.item(initial+1)) throw std::runtime_error("Duplicate cross-world item after reopen");
    }
    session.check(location);
    session.check(location);
    session.poll();
    Json result={{"step",step},{"profile",me.at("game")},{"location",location},{"binding",session.binding()},
                 {"received",received ? *received : Json(nullptr)},{"ready",session.ready()}};
    if (!session.ready()) throw std::runtime_error("Native room rejected the submitted check: "+session.status());
    std::ofstream(local/("room-step-"+std::to_string(step)+".json")) << result.dump();
}
