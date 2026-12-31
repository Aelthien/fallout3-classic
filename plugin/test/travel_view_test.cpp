#include "../src/travel_view.h"
#include <cassert>
#include "../src/travel_world.h"
int main() {
    assert(IsOverworld("ClassicOverworld") && IsOverworld("FEOverworld"));
    assert(IsTownWorld("ClassicTown_Port") && IsTownWorld("FEMap_Port") && IsTownWorld("FEIronclad"));
    assert(IsTravelSection("ClassicSection_Port") && IsTravelSection("FEIroncladCity"));
    assert(!IsTravelSection("WastelandNV") && !IsTravelSection("Freeside"));
    assert(!IsTownWorld(nullptr) && !IsOverworld(nullptr) && !IsTravelSection(nullptr));
    auto grid=[](int i,int j){ return abs(i)<=2 && abs(j)<=2; };
    auto view=[&](float x,float y,float a,float w,float old=0) {
        return TravelVisibleWidth(x,y,a,w,old,.016f,grid);
    };
    assert(view(2048,2048,.5625f,9280)==9280);
    assert(view(4096,2048,.5625f,9280)==7936);
    assert(view(6144,2048,.5625f,6400)==5888);
    assert(view(-2048,2048,.5625f,6400)==5888);
    assert(view(2048,6144,1,6400)==5888);
    assert(view(2048,2048,.5625f,6400,5000)>5000 && view(2048,2048,.5625f,6400,5000)<5100);
    assert(TravelVisibleWidth(2048,2048,1,8000,0,.016f,[](int i,int j){return i!=2 || j!=2;})==5888);
    assert(view(50000,50000,1,6400)==2048);
}
