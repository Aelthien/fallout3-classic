// Self-check for nav.h on small hand-made meshes. Built into the same test program as turns_test.
#include "../src/nav.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { printf("nav_test FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

// An L-shaped floor made of three 300x300 squares, each split into two triangles:
//
//   (0,600) +-----+
//           |  C  |
//   (0,300) +-----+-----+ (600,300)
//           |  A  |  B  |
//     (0,0) +-----+-----+ (600,0)
//
// Walking from the far end of B to the top of C has to turn the inside corner at (300,300).
static const float kVerts[] = {
	0, 0, 0,     300, 0, 0,    600, 0, 0,		// 0 1 2
	0, 300, 0,   300, 300, 0,  600, 300, 0,		// 3 4 5
	0, 600, 0,   300, 600, 0,					// 6 7
};
static const NavTri kTris[] = {
	{ { 0, 1, 4 }, { -1, 2, 1 }, 0 },	// 0: A lower
	{ { 0, 4, 3 }, { 0, 4, -1 }, 0 },	// 1: A upper
	{ { 1, 5, 4 }, { 3, -1, 0 }, 0 },	// 2: B upper
	{ { 1, 2, 5 }, { -1, -1, 2 }, 0 },	// 3: B lower
	{ { 3, 4, 7 }, { 1, -1, 5 }, 0 },	// 4: C lower
	{ { 3, 7, 6 }, { 4, -1, -1 }, 0 },	// 5: C upper
};

// Two 300x300 rooms joined by a doorway 100 wide (x 300..400 at y 300..320):
//
//   (0,620) +-----------+ (300,620)... room 2 spans x 200..500, y 320..620
//   room 1 spans x 200..500, y 0..300; the door strip is x 300..400, y 300..320.
static const float kDoorVerts[] = {
	200, 0, 0,    500, 0, 0,    500, 300, 0,   400, 300, 0,   300, 300, 0,   200, 300, 0,	// 0-5 room 1
	300, 320, 0,  400, 320, 0,																// 6 7 door far side
	200, 320, 0,  500, 320, 0,  500, 620, 0,   200, 620, 0,									// 8-11 room 2
};
static const NavTri kDoorTris[] = {
	// room 1 as a fan around vertex 0: (0,1,2) (0,2,3) (0,3,4) (0,4,5)
	{ { 0, 1, 2 }, { -1, -1, 1 }, 0 },		// 0
	{ { 0, 2, 3 }, { 0, -1, 2 }, 0 },		// 1
	{ { 0, 3, 4 }, { 1, 4, 3 }, 0 },		// 2: edge 3-4 is the doorway
	{ { 0, 4, 5 }, { 2, -1, -1 }, 0 },		// 3
	// door strip: (4,3,7) (4,7,6)
	{ { 4, 3, 7 }, { 2, -1, 5 }, 0 },		// 4
	{ { 4, 7, 6 }, { 4, 6, -1 }, 0 },		// 5: edge 7-6 is the far doorway
	// room 2 as a fan around vertex 10: (6,7,10) (7,9,10) (6,10,11) (8,6,11)
	{ { 6, 7, 10 }, { 5, 7, 8 }, 0 },		// 6
	{ { 7, 9, 10 }, { -1, -1, 6 }, 0 },		// 7
	{ { 6, 10, 11 }, { 6, -1, 9 }, 0 },		// 8
	{ { 8, 6, 11 }, { -1, 8, -1 }, 0 },		// 9
};

int nav_test()
{
	NavMeshView m = { kVerts, 8, kTris, 6 };
	std::vector<NavPoint> path;

	// Which triangle is under a point.
	CHECK(NavFindTriangle(m, 450, 60, 0, false) == 3);
	CHECK(NavFindTriangle(m, 60, 450, 0, false) == 5 || NavFindTriangle(m, 60, 450, 0, false) == 4);
	CHECK(NavFindTriangle(m, 450, 450, 0, false) == -1);		// the missing square
	CHECK(NavFindTriangle(m, 450, 450, 0, true) >= 0);			// nearest still answers
	CHECK(NavFindTriangle(m, 450, 60, 400, false) == -1);		// another storey

	// Same triangle: straight there.
	CHECK(NavFindPath(m, { 450, 60, 0 }, { 540, 120, 0 }, path));
	CHECK(path.size() == 1 && path[0].x == 540 && path[0].y == 120);

	// Straight line available across several wide triangles: no way points added.
	CHECK(NavFindPath(m, { 570, 150, 0 }, { 30, 150, 0 }, path));
	CHECK(path.size() == 1);

	// Round the inside corner: the direct line from B to C leaves the floor, so there must be a way
	// point, and every way point must be on the floor (not in the missing square).
	CHECK(NavFindPath(m, { 570, 30, 0 }, { 270, 570, 0 }, path));
	CHECK(path.size() >= 2);
	for (const NavPoint& p : path)
		CHECK(!(p.x > 300.01f && p.y > 300.01f));
	CHECK(path.back().x == 270 && path.back().y == 570);

	// A goal off the mesh ends at the nearest triangle instead of failing.
	CHECK(NavFindPath(m, { 570, 30, 0 }, { 450, 450, 0 }, path));
	CHECK(!path.empty());
	CHECK(NavFindTriangle(m, path.back().x, path.back().y, 0, false) >= 0);

	// A start off the mesh snaps to the nearest triangle rather than failing.
	CHECK(NavFindPath(m, { 450, 450, 0 }, { 30, 30, 0 }, path));

	// A broken triangle (vertex index out of range) is ignored, not followed.
	NavTri bad[6];
	for (int i = 0; i < 6; ++i) bad[i] = kTris[i];
	bad[5].v[2] = 999;
	NavMeshView broken = { kVerts, 8, bad, 6 };
	CHECK(NavFindPath(broken, { 570, 30, 0 }, { 270, 450, 0 }, path));

	// An island: C cut off from A (the two edges between them unlinked). A goal on C cannot be reached;
	// the route ends on the reached part nearest to it (A), not nowhere.
	NavTri cut[6];
	for (int i = 0; i < 6; ++i) cut[i] = kTris[i];
	cut[1].edge[1] = -1;
	cut[4].edge[0] = -1;
	NavMeshView island = { kVerts, 8, cut, 6 };
	CHECK(NavFindPath(island, { 570, 30, 0 }, { 150, 570, 0 }, path));
	CHECK(!path.empty() && path.back().y < 300.01f && path.back().x < 300.01f);
	// And when nothing reached is nearer the goal than the start is, there is no route.
	CHECK(!NavFindPath(island, { 150, 290, 0 }, { 150, 310, 0 }, path));

	// A floor overhead: the ground square A only, and a platform 62 up over where B would be, joined to
	// nothing. A walker on the ground under the platform starts from the ground's map, not the platform's.
	static const float upVerts[] = { 0, 0, 0,  300, 0, 0,  0, 300, 0,  300, 300, 0,   300, 0, 62,  600, 0, 62,  600, 300, 62 };
	static const NavTri upTris[] = { { { 0, 1, 3 }, { -1, -1, 1 }, 0 }, { { 0, 3, 2 }, { 0, -1, -1 }, 0 }, { { 4, 5, 6 }, { -1, -1, -1 }, 0 } };
	NavMeshView overhead = { upVerts, 7, upTris, 3 };
	CHECK(NavFindPath(overhead, { 450, 60, 0 }, { 30, 30, 0 }, path));
	CHECK(path.back().x == 30 && path.back().y == 30);
	// A point far above both (10000 up, over the platform's far corner) is nearest the platform across, not
	// the ground square because it is a few units higher or lower: height weighs at most a storey.
	CHECK(NavFindTriangle(overhead, 580, 20, 10000, true) == 2);
	CHECK(NavFindTriangle(overhead, 20, 20, 10000, true) != 2);
	// The surface's height is taken at the point: a ramp from 0 to 300 high is 30 under a walker at its foot.
	static const float rampVerts[] = { 0, 0, 0,  300, 0, 300,  0, 300, 0 };
	static const NavTri rampTris[] = { { { 0, 1, 2 }, { -1, -1, -1 }, 0 } };
	NavMeshView ramp = { rampVerts, 3, rampTris, 1 };
	CHECK(NavFindTriangle(ramp, 30, 30, 30, false) == 0);

	// Two squares side by side whose shared edge is linked on neither side (and a third, a storey up, on
	// the same edge): stitched, a route crosses from one to the next; the one above stays apart.
	static const float seamVerts[] = { 0, 0, 0,  300, 0, 0,  300, 300, 0,  0, 300, 0,  600, 0, 0,  600, 300, 0,  300, 0, 200,  300, 300, 200,  600, 0, 200 };
	std::vector<NavTri> seam = { { { 0, 1, 2 }, { -1, -1, 1 }, 0 }, { { 0, 2, 3 }, { 0, -1, -1 }, 0 },
		{ { 1, 4, 5 }, { -1, -1, 3 }, 0 }, { { 1, 5, 2 }, { 2, -1, -1 }, 0 }, { { 6, 8, 7 }, { -1, -1, -1 }, 0 } };
	NavMeshView apart = { seamVerts, 9, seam.data(), 5 };
	CHECK(NavFindPath(apart, { 50, 150, 0 }, { 550, 150, 0 }, path) && path.back().x < 300.01f);	// stops at the seam
	CHECK(NavStitch(seamVerts, seam) == 1);
	NavMeshView joined = { seamVerts, 9, seam.data(), 5 };
	CHECK(NavFindPath(joined, { 50, 150, 0 }, { 550, 150, 0 }, path) && path.back().x == 550);
	CHECK(seam[4].edge[0] == -1 && seam[4].edge[1] == -1 && seam[4].edge[2] == -1);

	// Through a doorway: even when a straight line would fit diagonally through the opening, the
	// route passes the middle of the door on both sides, so the walker clears the frame.
	NavMeshView door = { kDoorVerts, 12, kDoorTris, 10 };
	CHECK(NavFindPath(door, { 340, 200, 0 }, { 360, 420, 0 }, path));
	bool nearSide = false, farSide = false;
	for (const NavPoint& p : path)
	{
		if (p.x == 350 && p.y == 300) nearSide = true;
		if (p.x == 350 && p.y == 320) farSide = true;
	}
	CHECK(nearSide && farSide);
	CHECK(path.back().x == 360 && path.back().y == 420);
	// An edge to keep off: with the door's near edge (middle 350, 300) avoided there is no way between the rooms.
	std::vector<NavPoint> avoid = { { 350, 300, 0 } };
	CHECK(NavFindPath(door, { 250, 50, 0 }, { 360, 420, 0 }, path, &avoid));	// ends in room 1, as near as it gets
	CHECK(path.back().y < 300.01f);

	printf("nav_test: all checks passed\n");
	return 0;
}
