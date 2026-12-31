#define DIRECTINPUT_VERSION 0x0800
#include "../src/mouse_state.h"
#include <cstdio>
#include "../src/travel_view.h"
#include "../src/npc_orders.h"

#define CHECK(x) do { if (!(x)) { printf("mouse_test failed at %d: %s\\n", __LINE__, #x); return 1; } } while (0)

int mouse_test()
{
	const NavPoint a = {0,0,0}, b = {200,0,0};
	CHECK(NpcDispatch(false,false,0,0,a,b) == NpcAction::Send);
	CHECK(NpcDispatch(true,false,20,300,a,b) == NpcAction::Wait);
	CHECK(NpcDispatch(true,false,500,600,a,b) == NpcAction::Send);
	CHECK(NpcDispatch(false,true,0,100,a,b) == NpcAction::Wait);
	CHECK(NpcDispatch(false,true,60,160,a,b) == NpcAction::Send);
	CHECK(NpcDispatch(false,true,0,250,{12,0,0},a) == NpcAction::Duplicate);
	CHECK(NpcDispatch(false,true,0,250,{0,0,80},a) == NpcAction::Send);
	CHECK(NpcDispatch(false,false,0,50,a,a) == NpcAction::Send);
	TravelStop stop;
	CHECK(!stop.ready(true, 10, 20, 100));
	CHECK(!stop.ready(true, 10, 20, 299));
	CHECK(stop.ready(true, 10, 20, 300));
	CHECK(!stop.ready(true, 12, 20, 301));
	CHECK(!stop.ready(false, 12, 20, 600));
	CHECK(!stop.ready(true, 12, 20, 601));
	CHECK(stop.ready(true, 12, 20, 801));
	TravelNearest nearest(384);
	nearest.consider(1, 384, 1);
	CHECK(!nearest.id);
	nearest.consider(7, 384, 0);
	CHECK(nearest.id == 7);
	nearest.consider(6, 10, 12);
	nearest.consider(4, -10, -12);
	nearest.consider(2, 90, 100);
	CHECK(nearest.id == 4);
	MouseState mouse;
	DIMOUSESTATE2 data = {};
	data.lX = 13;
	data.lY = -7;
	data.lZ = WHEEL_DELTA;
	data.rgbButtons[7] = 0x80;
	mouse.Poll(&data, sizeof(data), true, true);
	CHECK(!data.lX && !data.lY && data.lZ == WHEEL_DELTA && data.rgbButtons[7] == 0x80);

	DIDEVICEOBJECTDATA events[] = {
		{ DIMOFS_X, 8 }, { DIMOFS_BUTTON0, 0x80 }, { DIMOFS_Y, 4 },
		{ DIMOFS_BUTTON0, 0 }, { DIMOFS_Z, WHEEL_DELTA }
	};
	CHECK(mouse.Events(events, sizeof(events[0]), 5, false, true, true, 100) == 3);
	CHECK(events[0].dwOfs == DIMOFS_BUTTON0 && events[1].dwData == 0 && events[2].dwOfs == DIMOFS_Z);
	CHECK(mouse.Held(0, 120) && !mouse.Held(0, 140));
	DIMOUSESTATE state = {};
	mouse.Poll(&state, sizeof(state), true, true);
	CHECK(state.rgbButtons[0] == 0x80);
	state = {};
	mouse.Poll(&state, sizeof(state), true, true);
	CHECK(state.rgbButtons[0] == 0);

	DIDEVICEOBJECTDATA_DX3 legacy[] = {{ DIMOFS_Y, 7 }, { DIMOFS_BUTTON1, 0x80 }};
	CHECK(mouse.Events(legacy, sizeof(legacy[0]), 2, true, true, true, 150) == 1);
	CHECK(legacy[0].dwOfs == DIMOFS_BUTTON1 && !mouse.pending[1]);
	CHECK(mouse.Events(legacy, sizeof(legacy[0]), 1, false, false, false, 160) == 0);
	mouse.Press(1, 170);
	state.lZ = WHEEL_DELTA;
	mouse.Poll(&state, sizeof(state), true, false);
	CHECK(!state.lZ && !state.rgbButtons[1] && !mouse.pending[1]);

	state.lX = -23;
	state.lY = 8;
	mouse.Poll(&state, sizeof(state), false, true);
	CHECK(state.lX == -23 && state.lY == 8);
	DIDEVICEOBJECTDATA motion[] = {{ DIMOFS_X, 8 }, { DIMOFS_Y, 3 }};
	CHECK(mouse.Events(motion, sizeof(motion[0]), 2, false, false, true, 180) == 2);
	CHECK(motion[0].dwData == 8 && motion[1].dwData == 3);
	// A walk order must not reinsert a physical click after xNVSE has blocked it.
	MouseState orders;
	DIDEVICEOBJECTDATA click[] = {{ DIMOFS_BUTTON0, 0x80 }, { DIMOFS_BUTTON0, 0 }};
	orders.Events(click, sizeof(click[0]), 2, false, true, true, 200);
	orders.Press(1, 200);
	orders.Press(2, 200);
	data = {};
	orders.Poll(&data, sizeof(data), true, true, true);
	CHECK(orders.Held(0, 210) && orders.Held(1, 210));
	CHECK(!data.rgbButtons[0] && !data.rgbButtons[1] && data.rgbButtons[2] == 0x80);
	state = {};
	orders.Poll(&state, sizeof(state), true, true, false);
	CHECK(!state.rgbButtons[0]); // no stale click on menu entry
	orders.Press(0, 250);
	orders.Poll(&state, sizeof(state), true, true, false);
	CHECK(state.rgbButtons[0] == 0x80); // menu still receives short clicks
	state = {};
	orders.Poll(&state, sizeof(state), true, true, true);
	state.rgbButtons[0] = 0x80;
	orders.Poll(&state, sizeof(state), true, true, true);
	CHECK(state.rgbButtons[0] == 0x80); // intentional TapControl attack
	puts("mouse_test: all checks passed");
	return 0;
}
