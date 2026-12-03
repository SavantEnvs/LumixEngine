// Fuzzes OpenFBX (ofbx::load): binary and ASCII FBX parsing, deflate-compressed arrays,
// object graph, geometry triangulation and animation curves — what Lumix Studio's FBX
// importer runs on every model it imports.
#include <stddef.h>
#include <stdint.h>
#include "ofbx.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
	ofbx::IScene* scene = ofbx::load(data, (ofbx::usize)size, 0);
	if (!scene) return 0;
	volatile double sink = 0;
	for (int i = 0, c = scene->getMeshCount(); i < c; ++i) {
		const ofbx::Mesh* mesh = scene->getMesh(i);
		const ofbx::GeometryData& g = mesh->getGeometryData();
		ofbx::Vec3Attributes pos = g.getPositions();
		for (int j = 0; j < pos.count; ++j) sink = sink + pos.get(j).x;
		ofbx::Vec3Attributes nrm = g.getNormals();
		for (int j = 0; j < nrm.count; ++j) sink = sink + nrm.get(j).y;
		ofbx::Vec2Attributes uv = g.getUVs(0);
		for (int j = 0; j < uv.count; ++j) sink = sink + uv.get(j).x;
		for (int p = 0, pc = g.getPartitionCount(); p < pc; ++p) sink = sink + g.getPartition(p).triangles_count;
	}
	for (int i = 0, c = scene->getAnimationStackCount(); i < c; ++i) sink = sink + (scene->getAnimationStack(i) != nullptr);
	scene->destroy();
	return 0;
}
