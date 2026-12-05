#include "Session.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>

using Json = nlohmann::json;
static Json readJson(const std::filesystem::path& file) {
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Missing room probe input");
    return Json::parse(input);
}

// Each invocation runs in a fresh native AppContainer process. Checks and items
// flow exclusively through the production Session; the fixture describes only expectations.
void roomProof(int index, const std::filesystem::path& local) {
    const Json expected = readJson(local / "room-expected.json");
    std::ifstream order(local / "step.txt");
    int step=0; order >> step;
    if (step<1 || step>4) throw std::runtime_error("Unknown room probe step");
    const auto& me=expected.at(std::to_string(index));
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
