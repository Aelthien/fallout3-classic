#pragma once
#include "nav.h"

enum class NpcAction { Send, Wait, Duplicate };

inline NpcAction NpcDispatch(bool pending, bool following, unsigned queuedMs,
	unsigned sinceLastMs, NavPoint goal, NavPoint last)
{
	if (!pending && !following) return NpcAction::Send;
	const float dx = goal.x - last.x, dy = goal.y - last.y, dz = goal.z - last.z;
	// Match the arrival radius, but allow retrying a stalled destination.
	if (sinceLastMs < 500 && dx*dx + dy*dy + dz*dz <= 24.f*24.f)
		return NpcAction::Duplicate;
	if ((pending && queuedMs < 500) || sinceLastMs < 160)
		return NpcAction::Wait;
	return NpcAction::Send;
}
