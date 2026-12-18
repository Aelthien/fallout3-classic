// Path finding over one of the game's navigation meshes. Pure logic on plain arrays (no engine
// types), so nav_test.cpp can run it alone. The arrays have the layout the game keeps in memory,
// which is also the NAVM record layout: vertices are 3 floats, triangles are 16 bytes.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <queue>
#include <vector>

struct NavTri
{
	unsigned short v[3];	// vertex indices
	short edge[3];			// neighbour triangle across the edge v[i] -> v[(i+1)%3], or -1
	unsigned flags;
};

struct NavMeshView
{
	const float* verts;		// numVerts * 3
	unsigned numVerts;
	const NavTri* tris;
	unsigned numTris;
};

struct NavPoint { float x, y, z; };

namespace nav_detail {

inline NavPoint Vert(const NavMeshView& m, unsigned i) { return { m.verts[i * 3], m.verts[i * 3 + 1], m.verts[i * 3 + 2] }; }

inline NavPoint Centroid(const NavMeshView& m, const NavTri& t)
{
	NavPoint a = Vert(m, t.v[0]), b = Vert(m, t.v[1]), c = Vert(m, t.v[2]);
	return { (a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3, (a.z + b.z + c.z) / 3 };
}

// Twice the signed area of a-b-c seen from above: > 0 when c is left of a->b.
inline float Cross(const NavPoint& a, const NavPoint& b, const NavPoint& c)
{
	return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

inline float Dist(const NavPoint& a, const NavPoint& b)
{
	return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

inline bool Valid(const NavMeshView& m, const NavTri& t)
{
	return t.v[0] < m.numVerts && t.v[1] < m.numVerts && t.v[2] < m.numVerts;
}

// True when the segment a-b passes between p and q (seen from above).
inline bool Crosses(const NavPoint& a, const NavPoint& b, const NavPoint& p, const NavPoint& q)
{
	float d1 = Cross(a, b, p), d2 = Cross(a, b, q);
	float d3 = Cross(p, q, a), d4 = Cross(p, q, b);
	return ((d1 >= 0) != (d2 >= 0)) && ((d3 >= 0) != (d4 >= 0) || d3 == 0 || d4 == 0);
}

}

// The triangle under (x, y) whose surface is closest in height to z, or -1. With nearest = true a
// point off the mesh gets the triangle with the closest centre instead (same floor preferred).
// storey: a surface this far or more above or below z is another floor and does not count as "under".
inline int NavFindTriangle(const NavMeshView& m, float x, float y, float z, bool nearest, float storey = 150)
{
	using namespace nav_detail;
	NavPoint p = { x, y, z };
	int best = -1;
	float bestDz = storey;
	for (unsigned i = 0; i < m.numTris; ++i)
	{
		const NavTri& t = m.tris[i];
		if (!Valid(m, t)) continue;
		NavPoint a = Vert(m, t.v[0]), b = Vert(m, t.v[1]), c = Vert(m, t.v[2]);
		float d1 = Cross(a, b, p), d2 = Cross(b, c, p), d3 = Cross(c, a, p);
		bool inside = (d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0);
		if (!inside) continue;
		// The surface's height at the point (the triangle's plane there), not its corners' average: on a
		// slope the two differ by a storey.
		float nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y), ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
		float nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
		float surface = std::fabs(nz) > 1e-3f ? a.z - (nx * (x - a.x) + ny * (y - a.y)) / nz : (a.z + b.z + c.z) / 3;
		float dz = std::fabs(surface - z);
		if (dz < bestDz) { bestDz = dz; best = (int)i; }
	}
	if (best >= 0 || !nearest) return best;
	float bestD = 1e30f;
	for (unsigned i = 0; i < m.numTris; ++i)
	{
		if (!Valid(m, m.tris[i])) continue;
		NavPoint c = Centroid(m, m.tris[i]);
		// Strongly prefer the same floor, but only up to a storey's worth: a goal far above every triangle
		// (a charge on top of an Anchorage gun, 10000 up) made the highest triangle win, the one beside the
		// player, and the walk "arrived" at once (2026-11-25).
		float flat = std::sqrt((c.x - x) * (c.x - x) + (c.y - y) * (c.y - y));
		float d = flat + 4 * (std::min)(std::fabs(c.z - z), 300.0f);
		if (d < bestD) { bestD = d; best = (int)i; }
	}
	return best;
}

// A walkable route from start to goal as a list of points to walk to in order (the last is the goal,
// or the centre of the nearest triangle when the goal is off the mesh). False when start is off the
// mesh or no route exists.
// How: A* over triangles, way points at the middle of each crossed edge, then every way point that
// can be skipped without leaving the corridor is dropped.
// avoid (optional): edges whose middle lies within 40 units of one of these points are not crossed: the
// places where the walker stuck on an earlier try (the map says walkable, the world says no).
inline bool NavFindPath(const NavMeshView& m, NavPoint start, NavPoint goal, std::vector<NavPoint>& out, const std::vector<NavPoint>* avoid = nullptr)
{
	using namespace nav_detail;
	out.clear();
	// The walker stands on its start: a triangle 45 or more above or below the feet is a floor over or
	// under it, not the one it is on (a ruin in Springvale: no map on the ground inside, the upper floor's
	// 62 overhead; the route began up there and the walker stood under its first point, 2026-11-24).
	int from = NavFindTriangle(m, start.x, start.y, start.z, true, 45);
	int to = NavFindTriangle(m, goal.x, goal.y, goal.z, false);
	bool goalOnMesh = to >= 0;
	if (!goalOnMesh) to = NavFindTriangle(m, goal.x, goal.y, goal.z, true);
	if (from < 0 || to < 0) return false;
	NavPoint end = goalOnMesh ? goal : Centroid(m, m.tris[to]);

	// A* from `from` to `to`.
	std::vector<float> cost(m.numTris, 1e30f);
	std::vector<int> cameFrom(m.numTris, -1), cameEdge(m.numTris, -1);
	typedef std::pair<float, int> Entry;	// (cost so far + straight distance left, triangle)
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
	cost[from] = 0;
	open.push(Entry(0.0f, from));
	NavPoint target = Centroid(m, m.tris[to]);
	while (!open.empty())
	{
		int cur = open.top().second;
		open.pop();
		if (cur == to) break;
		NavPoint c = Centroid(m, m.tris[cur]);
		for (int e = 0; e < 3; ++e)
		{
			int next = m.tris[cur].edge[e];
			if (next < 0 || (unsigned)next >= m.numTris || !Valid(m, m.tris[next])) continue;
			if (avoid && !avoid->empty())
			{
				NavPoint a = Vert(m, m.tris[cur].v[e]), b = Vert(m, m.tris[cur].v[(e + 1) % 3]);
				NavPoint mid = { (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2 };
				bool blocked = false;
				for (const NavPoint& p : *avoid) blocked = blocked || Dist(mid, p) < 40;
				if (blocked) continue;
			}
			NavPoint n = Centroid(m, m.tris[next]);
			float g = cost[cur] + Dist(c, n);
			if (g < cost[next])
			{
				cost[next] = g;
				cameFrom[next] = cur;
				cameEdge[next] = e;
				open.push(Entry(g + Dist(n, target), next));
			}
		}
	}
	if (to != from && cameFrom[to] < 0)
	{
		// No way to the goal's triangle (it lies beyond the map gathered, or on an island of it): go as
		// far towards it as the map leads, to the reached triangle nearest the goal. Outdoors a far
		// click was a straight line into the first rock (2026-11-24).
		int best = -1;
		for (unsigned i = 0; i < m.numTris; ++i)
			if (cameFrom[i] >= 0 && (best < 0 || Dist(Centroid(m, m.tris[i]), goal) < Dist(Centroid(m, m.tris[best]), goal))) best = (int)i;
		if (best < 0 || Dist(Centroid(m, m.tris[best]), goal) >= Dist(start, goal)) return false;	// nothing reached lies nearer
		to = best;
		end = Centroid(m, m.tris[to]);
	}

	// Vertices on the mesh's outline (some edge through them has no neighbour): a short crossed edge
	// between two of them is a doorway or a gap between obstacles.
	std::vector<bool> onOutline(m.numVerts, false);
	for (unsigned i = 0; i < m.numTris; ++i)
	{
		const NavTri& t = m.tris[i];
		if (!Valid(m, t)) continue;
		for (int e = 0; e < 3; ++e)
			if (t.edge[e] < 0) onOutline[t.v[e]] = onOutline[t.v[(e + 1) % 3]] = true;
	}

	// The crossed edges, start to goal, pulled in from the corners so the walker does not hug walls.
	// narrow: a doorway-sized edge. The route always goes through its middle, never diagonally past
	// its corner: the walker is about 60 units wide and got stuck on door frames otherwise.
	struct Portal { NavPoint a, b, mid; bool narrow; };
	std::vector<Portal> portals;
	for (int t = to; t != from; t = cameFrom[t])
	{
		const NavTri& prev = m.tris[cameFrom[t]];
		int e = cameEdge[t];
		NavPoint a = Vert(m, prev.v[e]), b = Vert(m, prev.v[(e + 1) % 3]);
		float len = Dist(a, b);
		float inset = len > 0 ? (std::min)(28.0f, len * 0.3f) / len : 0;
		Portal p;
		p.a = { a.x + (b.x - a.x) * inset, a.y + (b.y - a.y) * inset, a.z + (b.z - a.z) * inset };
		p.b = { b.x + (a.x - b.x) * inset, b.y + (a.y - b.y) * inset, b.z + (a.z - b.z) * inset };
		p.mid = { (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2 };
		p.narrow = len < 130 && onOutline[prev.v[e]] && onOutline[prev.v[(e + 1) % 3]];
		portals.push_back(p);
	}
	std::reverse(portals.begin(), portals.end());

	// Walk from point to point, each time jumping to the furthest way point (or the goal) that can be
	// reached in a straight line through every edge in between.
	NavPoint at = start;
	size_t next = 0;	// first portal not yet passed
	while (next < portals.size())
	{
		size_t reach = next;	// index of the way point chosen: portals.size() means the goal
		for (size_t candidate = portals.size(); candidate > next; --candidate)
		{
			NavPoint aim = candidate == portals.size() ? end : portals[candidate].mid;
			bool clear = true;
			for (size_t k = next; k < candidate && clear; ++k)
				clear = !portals[k].narrow && Crosses(at, aim, portals[k].a, portals[k].b);
			if (clear) { reach = candidate; break; }
		}
		if (reach == portals.size()) break;
		at = portals[reach].mid;
		out.push_back(at);
		next = reach + 1;
	}
	out.push_back(end);
	return true;
}

// Joins edges that lie on each other but are linked on neither side (both ends within 2 units, middles
// less than 40 apart in height). Broken Steel's Citadel infirmary came up as its record's 400 triangles
// plus 52 the game adds when it loads, every seam between the two unlinked: the room the player wakes in
// was an island (2026-11-25). Returns how many were joined.
inline int NavStitch(const float* verts, std::vector<NavTri>& tris)
{
	std::map<std::tuple<long, long, long, long>, std::pair<size_t, int>> open;
	int joined = 0;
	for (size_t t = 0; t < tris.size(); ++t)
		for (int e = 0; e < 3; ++e)
		{
			if (tris[t].edge[e] != -1) continue;
			const float* a = verts + tris[t].v[e] * 3;
			const float* b = verts + tris[t].v[(e + 1) % 3] * 3;
			std::tuple<long, long, long, long> key(std::lround(a[0] / 2), std::lround(a[1] / 2), std::lround(b[0] / 2), std::lround(b[1] / 2));
			if (std::make_pair(std::get<2>(key), std::get<3>(key)) < std::make_pair(std::get<0>(key), std::get<1>(key)))
				key = std::make_tuple(std::get<2>(key), std::get<3>(key), std::get<0>(key), std::get<1>(key));
			auto it = open.find(key);
			if (it == open.end()) { open[key] = std::make_pair(t, e); continue; }
			const NavTri& o = tris[it->second.first];
			float zHere = (a[2] + b[2]) / 2, zThere = (verts[o.v[it->second.second] * 3 + 2] + verts[o.v[(it->second.second + 1) % 3] * 3 + 2]) / 2;
			if (std::fabs(zHere - zThere) < 40)
			{
				tris[t].edge[e] = (short)it->second.first;
				tris[it->second.first].edge[it->second.second] = (short)t;
				++joined;
			}
			open.erase(it);
		}
	return joined;
}
