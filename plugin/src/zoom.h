// Pure zoom math helpers shared by main.cpp and turns_test.cpp (no engine types).
#pragma once
#include <algorithm>
#include <cmath>

inline float ClampZoom(float factor, float minZoom, float maxZoom)
{
	return (std::max)(minZoom, (std::min)(maxZoom, factor));
}

inline float StepZoom(float target, float step, float notches, float minZoom, float maxZoom)
{
	float scaled = target * std::pow(1.0f - step, notches);
	return ClampZoom(scaled, minZoom, maxZoom);
}

inline float SmoothZoom(float current, float target, float dt, float rate = 12.0f)
{
	float diff = target - current;
	if (std::fabs(diff) <= 0.0005f) return target;
	return current + diff * (1.0f - std::exp(-rate * dt));
}
