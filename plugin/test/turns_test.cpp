// Self-check for TurnScheduler. Built and run with the plugin; a failed check stops the build.
#include "../src/turns.h"
#include "../src/zoom.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { printf("turns_test FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int mouse_test();
int nav_test();	// nav_test.cpp

static Combatant C(unsigned id, int team, int sequence, float ap) { return { id, team, sequence, ap, 0, false }; }

int main()
{
	TurnScheduler t;

	// Order: sequence first, player's side wins ties, AP filled.
	t.Begin({ C(10, 1, 12, 7), C(1, 0, 12, 8), C(11, 1, 14, 6) });
	CHECK(t.Active() && t.Round() == 1);
	CHECK(t.Current()->id == 11 && t.Current()->ap == 6);
	t.EndTurn();
	CHECK(t.Current()->id == 1);
	t.EndTurn();
	CHECK(t.Current()->id == 10);

	// Spending: clamps at zero, marks the turn spent.
	t.Spend(3);
	CHECK(t.Current()->ap == 4 && !t.TurnSpent());
	t.Spend(100);
	CHECK(t.Current()->ap == 0 && t.TurnSpent());

	// New round refills everyone.
	t.EndTurn();
	CHECK(t.Round() == 2 && t.Current()->id == 11 && t.Current()->ap == 6);
	CHECK(t.Find(10)->ap == 7);

	// The last member of a side dies out of turn: the fight is over at once.
	t.Kill(1);
	CHECK(t.Over() && !t.Active() && t.Current() == nullptr);

	// Death out of turn with the side still standing: the dead one is skipped from then on.
	t.Begin({ C(1, 0, 10, 8), C(2, 0, 9, 8), C(10, 1, 8, 7) });
	t.Kill(2);
	CHECK(t.Active() && t.Current()->id == 1);
	t.EndTurn();
	CHECK(t.Current()->id == 10);
	t.EndTurn();
	CHECK(t.Round() == 2 && t.Current()->id == 1);

	// Death during the dying combatant's own turn passes the turn on.
	t.Begin({ C(1, 0, 10, 8), C(10, 1, 9, 7), C(11, 1, 8, 7) });
	t.EndTurn();
	CHECK(t.Current()->id == 10);
	t.Kill(10);
	CHECK(t.Active() && t.Current()->id == 11);

	// Last enemy dies mid-turn: fight ends, no current combatant.
	t.Kill(11);
	CHECK(!t.Active() && t.Current() == nullptr);
	t.EndTurn();	// harmless when inactive
	t.Spend(1);

	// Joining late: acts at the end of the round, once.
	t.Begin({ C(1, 0, 10, 8), C(10, 1, 9, 7) });
	t.Add(C(12, 1, 99, 5));
	t.Add(C(12, 1, 99, 5));
	CHECK(t.All().size() == 3);
	t.EndTurn();
	t.EndTurn();
	CHECK(t.Current()->id == 12 && t.Current()->ap == 5 && t.Round() == 1);
	t.EndTurn();
	CHECK(t.Round() == 2 && t.Current()->id == 1);

	// A fight that starts with one side only is over at once.
	t.Begin({ C(1, 0, 10, 8) });
	CHECK(!t.Active());

	// Slight smooth zoom helpers: clamping, stepping, and exponential smoothing.
	CHECK(ClampZoom(0.50f, 0.72f, 1.35f) == 0.72f);
	CHECK(ClampZoom(2.00f, 0.72f, 1.35f) == 1.35f);
	CHECK(ClampZoom(1.05f, 0.72f, 1.35f) == 1.05f);
	CHECK(StepZoom(1.00f, 0.07f, 10.0f, 0.72f, 1.35f) == 0.72f);
	CHECK(StepZoom(1.00f, 0.07f, -10.0f, 0.72f, 1.35f) == 1.35f);
	float zIn = StepZoom(1.00f, 0.07f, 1.0f, 0.72f, 1.35f);
	CHECK(zIn > 0.92f && zIn < 0.94f);
	float zSmoothed = SmoothZoom(1.00f, zIn, 0.05f);
	CHECK(zSmoothed < 1.00f && zSmoothed > zIn);
	CHECK(SmoothZoom(1.00f, 1.0002f, 0.016f) == 1.0002f);

	CameraWorldKey city{3, "FEIroncladCity"};
	CHECK(city.matches(city));
	CHECK(!city.matches({2, "FEIronclad"}));
	CHECK(!city.matches({3, nullptr}));
	CHECK(!city.matches({4, city.editorID}));
	CHECK(TravelBaseWidth(true, false, 1600, 0) == 6400);
	CHECK(TravelBaseWidth(true, true, 1600, 2731) == 2731);
	CHECK(TravelBaseWidth(false, false, 1600, 0) == 1000);
	CHECK(TravelBaseWidth(false, false, 1500, 0) == 1000);
	CHECK(TravelBaseWidth(false, false, 2000, 0) == 1000);

	// Overworld -> town preserves zoom. Entering a section snaps immediately.
	float current = 1.22f, target = 1.45f;
	ApplyMapExitZoom(true, true, current, target, .78f, 1.45f);
	CHECK(current == 1.22f && target == 1.45f);
	ApplyMapExitZoom(true, false, current, target, .78f, 1.45f);
	CHECK(current == 1.f && target == 1.f);
	CHECK(kTravelGameplayWidth * current == 1000.f);
	CHECK(kTravelGameplayWidth * StepZoom(target, .08f, 1.f, .78f, 1.45f) < 1000.f);
	current = .84f;
	target = .78f;
	ApplyMapExitZoom(false, false, current, target, .78f, 1.45f);
	CHECK(current == .84f && target == .78f);
	ApplyMapExitZoom(true, false, current, target, .78f, 1.45f);
	CHECK(current == 1.f && target == 1.f);

	printf("turns_test: all checks passed\n");
	if (mouse_test()) return 1;
	return nav_test();
}
