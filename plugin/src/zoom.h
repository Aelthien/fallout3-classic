// Pure zoom math helpers shared by main.cpp and turns_test.cpp (no engine types).
#pragma once
#include <algorithm>
#include <cmath>

inline float ClampZoom(float factor, float minZoom, float maxZoom)
{
	return (std::max)(minZoom, (std::min)(maxZoom, factor));
}

// Reset both ends of smoothing before the first playable cell computes its width.
inline void ApplyMapExitZoom(bool wasMap, bool isMap, float& current, float& target,
                             float minZoom, float maxZoom)
{
	if (wasMap && !isMap)
		current = target = ClampZoom(1.0f, minZoom, maxZoom);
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

constexpr float kTravelScale = 4.f;

// The world or its editor ID can arrive after the cell. Compare identity only,
// never dereference a saved pointer after a load.
struct CameraWorldKey
{
	unsigned world{};
	const char* editorID{};

	bool matches(CameraWorldKey next) const
	{
		return world == next.world && editorID == next.editorID;
	}
};

// Travel map sections share a base width, including direct loads.
constexpr float kTravelGameplayWidth = 1000.f;

inline float TravelBaseWidth(bool map, bool town, float exteriorWidth, float townWidth)
{
	if (town) return townWidth;
	return map ? exteriorWidth * kTravelScale : kTravelGameplayWidth;
}
