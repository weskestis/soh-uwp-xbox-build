#include "Protocol.h"
#include <cassert>
using namespace zelda::ap;
int main() {
    Protocol p; p.game="Majora's Mask Recompiled"; p.name="Termina";p.url="ws://example";p.expectedSeed="seed";
    const Json hello={{"cmd","RoomInfo"},{"seed_name","seed"}};
    assert(p.accept(hello).at(0).at("items_handling")==7);
    auto connected=Json{{"cmd","Connected"},{"team",0},{"slot",2},{"slot_data",Json::object()},
        {"checked_locations",{1}},{"missing_locations",{2}},{"slot_info",{{"2",{{"game",p.game}}}}}};
    p.accept(connected);
    assert(p.ready && p.locations.size()==2 && p.confirmed.count(1));
    Json item={{"item",333},{"player",1},{"location",2},{"flags",1}};
    auto items=Json{{"cmd","ReceivedItems"},{"index",1},{"items",Json::array({item})}};
    assert(p.accept(items).at(0).at("cmd")=="Sync" && p.items.empty());
    items["index"]=0;
    p.accept(items);p.accept(items);
    assert(p.items.size()==1 && !p.awaitingSync);
    bool failed=false; items["items"][0]["item"]=222;
    try{p.accept(items);}catch(const PacketError&){failed=true;} assert(failed);
    p.reconnect();p.accept(hello);connected["slot"]=1;
    failed=false;try{p.accept(connected);}catch(const PacketError&){failed=true;} assert(failed);
}
