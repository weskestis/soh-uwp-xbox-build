#pragma once
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <nlohmann/json.hpp>

namespace zelda::ap {
// All methods run on the game thread. Socket callbacks queue bytes only.
class Session {
public:
    explicit Session(std::string game, int handling = 7);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    void poll();
    bool enabled() const;
    bool ready() const;
    const std::string& status() const;
    const std::string& binding() const;
    std::string bindingDigest() const;
    const nlohmann::json& slotData() const;
    const std::set<int64_t>& locations() const;
    const nlohmann::json* item(size_t absoluteIndex) const;
    void check(int64_t location);
    void goal();
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
