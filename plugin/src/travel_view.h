#pragma once
#include <cmath>

// North-up. The overhead renderer doubles Classic's width, so Classic's full
// width is the half-width of the final view. Leave room for the next step.
template<class Attached>
float TravelVisibleWidth(float x, float y, float aspect, float requested,
                         float previous, float dt, Attached attached)
{
    if (!(aspect > 0 && requested > 0)) return requested;
    constexpr float cell = 4096, margin = 256;
    float limit = requested;
    // The active 5x5 grid can reach at most 2.5 cells in both directions.
    int cx = int(floorf(x / cell)), cy = int(floorf(y / cell));
    for (int i = cx - 3; i <= cx + 3; ++i)
        for (int j = cy - 3; j <= cy + 3; ++j)
        {
            float dx = fabsf((i + .5f) * cell - x) - cell / 2 - margin;
            float dy = (fabsf((j + .5f) * cell - y) - cell / 2 - margin) / aspect;
            float edge = fmaxf(dx, dy);
            if (edge < limit && !attached(i, j)) limit = edge;
        }
    // Avoid a degenerate frustum while teleporting or at the map boundary.
    limit = fminf(requested, fmaxf(2048, limit));
    if (previous > 0 && previous < limit)
        return fminf(limit, previous + dt * 3200);
    return limit;
}

// Sample actual XY motion as well as walk intent. Use a fixed anchor so
// small per-frame changes cannot count as standing still at high FPS.
struct TravelStop
{
    float x{}, y{};
    unsigned since{};
    bool tracking{};

    bool ready(bool eligible, float px, float py, unsigned now)
    {
        if (!eligible) { tracking = false; return false; }
        float dx = px - x, dy = py - y;
        if (!tracking || dx * dx + dy * dy > 1.f)
        {
            x = px;
            y = py;
            since = now;
            tracking = true;
        }
        return now - since >= 200;
    }
};

struct TravelNearest
{
    float distanceSquared;
    unsigned id{};
    explicit TravelNearest(float radius) : distanceSquared(radius * radius) {}
    void consider(unsigned marker, float dx, float dy)
    {
        float d = dx * dx + dy * dy;
        if (d < distanceSquared || (d == distanceSquared && (!id || marker < id)))
        {
            distanceSquared = d;
            id = marker;
        }
    }
};
