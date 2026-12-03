// Known-answer checker for OpenFBX, used by mayhem/test.sh: loads an FBX file and prints a
// summary (mesh / geometry / vertex / index / triangle counts and a rounded position sum)
// that test.sh compares with a golden value.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include "ofbx.h"

int main(int argc, char** argv) {
	if (argc < 2) { fprintf(stderr, "usage: %s file.fbx\n", argv[0]); return 2; }
	FILE* f = fopen(argv[1], "rb");
	if (!f) { perror(argv[1]); return 2; }
	std::vector<unsigned char> buf;
	unsigned char tmp[65536];
	size_t n;
	while ((n = fread(tmp, 1, sizeof(tmp), f)) > 0) buf.insert(buf.end(), tmp, tmp + n);
	fclose(f);
	ofbx::IScene* scene = ofbx::load(buf.data(), (ofbx::usize)buf.size(), 0);
	if (!scene) { printf("load failed: %s\n", ofbx::getError()); return 1; }
	long verts = 0, tris = 0, normals = 0;
	double sum = 0;
	for (int i = 0; i < scene->getMeshCount(); ++i) {
		const ofbx::GeometryData& g = scene->getMesh(i)->getGeometryData();
		ofbx::Vec3Attributes p = g.getPositions();
		verts += p.count;
		for (int j = 0; j < p.count; ++j) { ofbx::Vec3 v = p.get(j); sum += v.x + v.y + v.z; }
		normals += g.getNormals().count;
		for (int k = 0; k < g.getPartitionCount(); ++k) tris += g.getPartition(k).triangles_count;
	}
	if (fabs(sum) < 0.05) sum = 0;
	printf("meshes=%d geometries=%d anim_stacks=%d vertices=%ld normals=%ld triangles=%ld possum=%.1f\n",
		scene->getMeshCount(), scene->getGeometryCount(), scene->getAnimationStackCount(), verts, normals, tris, sum);
	scene->destroy();
	return 0;
}
