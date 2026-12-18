// Turn order and action points. Pure logic: no engine types, so turns_test.cpp can run it alone.
#pragma once
#include <algorithm>
#include <vector>

struct Combatant
{
	unsigned id;	// whatever the caller uses to find the actor again
	int team;		// 0 = the player's side
	int sequence;	// higher acts first
	float maxAP;
	float ap;
	bool alive;
};

class TurnScheduler
{
public:
	// Starts a fight. Order: sequence high to low; on a tie the player's side first, then the order given.
	void Begin(std::vector<Combatant> list)
	{
		order_ = std::move(list);
		std::stable_sort(order_.begin(), order_.end(), [](const Combatant& a, const Combatant& b) {
			return a.sequence != b.sequence ? a.sequence > b.sequence : a.team < b.team;
		});
		for (Combatant& c : order_) { c.ap = c.maxAP; c.alive = true; }
		current_ = 0;
		round_ = 1;
		active_ = !Over();
	}

	void End() { order_.clear(); active_ = false; }
	bool Active() const { return active_; }
	int Round() const { return round_; }
	const std::vector<Combatant>& All() const { return order_; }
	Combatant* Current() { return active_ ? &order_[current_] : nullptr; }

	Combatant* Find(unsigned id)
	{
		for (Combatant& c : order_) if (c.id == id) return &c;
		return nullptr;
	}

	// Takes AP from whoever's turn it is. Never goes below zero.
	void Spend(float ap)
	{
		if (Combatant* c = Current()) c->ap = (std::max)(0.0f, c->ap - ap);
	}

	bool TurnSpent() { Combatant* c = Current(); return !c || c->ap <= 0 || !c->alive; }

	// Moves to the next living combatant. Passing the end of the order starts a new round with full AP.
	void EndTurn()
	{
		if (!active_) return;
		if (Over()) { active_ = false; return; }
		do
		{
			if (++current_ >= order_.size())
			{
				current_ = 0;
				++round_;
				for (Combatant& c : order_) c.ap = c.maxAP;
			}
		} while (!order_[current_].alive);
	}

	// A combatant died. If it was its turn, the turn passes on.
	void Kill(unsigned id)
	{
		Combatant* c = Find(id);
		if (!c || !c->alive) return;
		c->alive = false;
		if (Over()) active_ = false;
		else if (c == &order_[current_]) EndTurn();
	}

	// Someone joins a running fight: acts last in the current round.
	void Add(Combatant c)
	{
		if (Find(c.id)) return;
		c.ap = c.maxAP;
		c.alive = true;
		order_.push_back(c);
	}

	// True when fewer than two sides have anyone alive.
	bool Over() const
	{
		int firstTeam = -1;
		for (const Combatant& c : order_)
		{
			if (!c.alive) continue;
			if (firstTeam < 0) firstTeam = c.team;
			else if (c.team != firstTeam) return false;
		}
		return true;
	}

private:
	std::vector<Combatant> order_;
	size_t current_ = 0;
	int round_ = 1;
	bool active_ = false;
};
