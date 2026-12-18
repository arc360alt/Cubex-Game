#include "Chunk.h"
#include "Tesselator.h"
#include "TileRenderer.h"
#include "culling/Culler.h"
#include "../../world/entity/Entity.h"
#include "../../world/level/tile/Tile.h"
#include "../../world/level/Region.h"
#include "../../world/level/chunk/LevelChunk.h"
#include "../../util/Mth.h"
#include "gles.h"

static const int LAYER_ALPHATEST = 1;   // (Tile::RENDERLAYER_ALPHATEST, protected there)
#include <cstring>
//#include "../../platform/time.h"

/*static*/ int Chunk::updates = 0;
/*static*/ int Chunk::originX = 0;
/*static*/ int Chunk::originZ = 0;
//static Stopwatch swRebuild;
//int* _layerChunks[3] = {0, 0, 0}; //Chunk::NumLayers];
//int _layerChunkCount[3] = {0, 0, 0};

Chunk::Chunk( Level* level_, int x, int y, int z, int size, int lists_, GLuint* ptrBuf/*= NULL*/)
:	level(level_),
	visible(false),
	compiled(false),
    _empty(true),
	xs(size), ys(size), zs(size),
	dirty(false),
	occlusion_visible(true),
	occlusion_querying(false),
	queued(false),
	lists(lists_),
	vboBuffers(ptrBuf),
	bb(0,0,0,1,1,1),
	t(Tesselator::instance)
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	, _cpuMeshReady(false)
	, _inFlight(false)
#endif
{
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	for (int i = 0; i < NumLayers; ++i) {
		_cpuVertexCount[i] = 0;
		_cpuEmpty[i] = true;
	}
	_cpuAllEmpty = true;
	_cpuSkyLit = false;
	_cpuCompiled = false;
#endif
	for (int l = 0; l < NumLayers; l++) {
		empty[l] = true;
		renderChunk[l].vboId = vboBuffers ? vboBuffers[l] : 0;
		renderChunk[l].vertexCount = 0;
	}

	radius = Mth::sqrt((float)(xs * xs + ys * ys + zs * zs)) * 0.5f;

	this->x = -999;
	setPos(x, y, z);
}

void Chunk::setPos( int x, int y, int z )
{
	if (x == this->x && y == this->y && z == this->z) return;

	reset();
	this->x = x;
	this->y = y;
	this->z = z;
	xm = x + xs / 2;
	ym = y + ys / 2;
	zm = z + zs / 2;

	const float xzg = 1.0f;
	const float yp = 2.0f;
	const float yn = 0.0f;
	bb.set(x-xzg, y-yn, z-xzg, x + xs+xzg, y + ys+yp, z + zs+xzg);

	//glNewList(lists + 2, GL_COMPILE);
	//ItemRenderer.renderFlat(AABB.newTemp(xRenderOffs - g, yRenderOffs - g, zRenderOffs - g, xRenderOffs + xs + g, yRenderOffs + ys + g, zRenderOffs + zs + g));
	//glEndList();
	setDirty();
}

void Chunk::translateToPos()
{
	glTranslatef2((float)x, (float)y, (float)z);
}

// Shared tessellation logic.
// cpuOnly=true  → uses tArg (background thread tesselator), stores into _cpuMesh[], NO GL calls.
// cpuOnly=false → uses t (global Tesselator::instance), uploads to GPU immediately (original path).
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
// Fold the block-light mesh's colours into the sky-light mesh: rgb becomes
// (sky + block) / 2, alpha block's share of it. The geometry is the same in
// both (only the light differs); if it somehow isn't, block light is left out.
static void foldLight(std::vector<uint8_t>& sky, int skyCount, const std::vector<uint8_t>& blk, int blkCount)
{
	const bool same = skyCount == blkCount && sky.size() == blk.size();
	for (int i = 0; i < skyCount; ++i) {
		VERTEX* a = (VERTEX*)sky.data() + i;
		unsigned char ca[4], cb[4] = { 0, 0, 0, 0 };
		memcpy(ca, &a->color, 4);
		if (same) memcpy(cb, &((const VERTEX*)blk.data() + i)->color, 4);
		const int ma = ca[0] > ca[1] ? (ca[0] > ca[2] ? ca[0] : ca[2]) : (ca[1] > ca[2] ? ca[1] : ca[2]);
		const int mb = cb[0] > cb[1] ? (cb[0] > cb[2] ? cb[0] : cb[2]) : (cb[1] > cb[2] ? cb[1] : cb[2]);
		unsigned char out[4];
		for (int c = 0; c < 3; ++c) out[c] = (unsigned char)((ca[c] + cb[c] + 1) / 2);
		out[3] = (unsigned char)(ma + mb > 0 ? (mb * 255 + (ma + mb) / 2) / (ma + mb) : 0);
		memcpy(&a->color, out, 4);
	}
}

void Chunk::rebuildTwoPass(Tesselator& tArg, bool cpuOnly)
{
	updates++;
	const int x0 = x, y0 = y, z0 = z;
	const int x1 = x + xs, y1 = y + ys, z1 = z + zs;
	bool newEmpty[NumLayers] = {true, true, true};
	bool newAllEmpty = true;
	LevelChunk::touchedSky = false;

	const int r = 1;
	Region region(level, x0 - r, y0 - r, z0 - r, x1 + r, y1 + r, z1 + r);
	TileRenderer tileRenderer(&region);
	tileRenderer.setTesselator(&tArg);
	// held / dropped light sources, as extra block light (kept alive for
	// the whole rebuild; the main thread may publish a newer one meanwhile)
	std::shared_ptr<const DynLightField> dynKeep = Region::getDynField();
	struct DynScope {
		DynScope(const DynLightField* f) { Region::dynField = f; }
		~DynScope() { Region::dynField = 0; }
	} dynScope(dynKeep.get());

	std::vector<uint8_t> mesh[NumLayers], blockMesh;
	int count[NumLayers] = {0, 0, 0};
	bool doRenderLayer[NumLayers] = {true, false, false};
	for (int l = 0; l < NumLayers; l++) {
		if (!doRenderLayer[l]) continue;
		bool renderNextLayer = false, rendered = false, started = false;
		int blockCount = 0;
		for (int pass = 0; pass < 2; ++pass) {
			Region::lightMode = pass == 0 ? 1 : 2;
			started = false;
			for (int yy = y0; yy < y1; yy++)
			for (int zz = z0; zz < z1; zz++)
			for (int xx = x0; xx < x1; xx++) {
				const int tileId = region.getTile(xx, yy, zz);
				if (tileId <= 0) continue;
				if (!started) {
					started = true;
					tArg.begin();
					tArg.offset((float)-originX, 0.0f, (float)-originZ);
				}
				Tile* tile = Tile::tiles[tileId];
				const int renderLayer = tile->getRenderLayer();
				if (tile == (Tile*)Tile::grass) {
					// its sides' biome-coloured overlay goes in the alpha-test layer
					if (l == LAYER_ALPHATEST) {
						const bool did = tileRenderer.tesselateGrassOverlay(xx, yy, zz);
						if (pass == 0) rendered |= did;
					} else if (l < LAYER_ALPHATEST) {
						renderNextLayer = true;
						doRenderLayer[LAYER_ALPHATEST] = true;
					}
				}
				if (renderLayer > l) {
					renderNextLayer = true;
					doRenderLayer[renderLayer] = true;
				} else if (renderLayer == l) {
					const bool did = tileRenderer.tesselateInWorld(tile, xx, yy, zz);
					if (pass == 0) rendered |= did;
				}
			}
			if (!started) break;
			if (pass == 0) tArg.endToCPU(mesh[l], count[l]);
			else tArg.endToCPU(blockMesh, blockCount);
			tArg.offset(0, 0, 0);
		}
		Region::lightMode = 0;
		if (started) foldLight(mesh[l], count[l], blockMesh, blockCount);
		else { mesh[l].clear(); count[l] = 0; rendered = false; }
		if (rendered) { newEmpty[l] = false; newAllEmpty = false; }
		if (!renderNextLayer) break;
	}

	if (cpuOnly) {
		for (int l = 0; l < NumLayers; ++l) {
			_cpuMesh[l].swap(mesh[l]);
			_cpuVertexCount[l] = count[l];
			_cpuEmpty[l] = newEmpty[l];
		}
		_cpuAllEmpty = newAllEmpty;
		_cpuSkyLit = LevelChunk::touchedSky;
		_cpuCompiled = true;
		return;
	}
#ifdef USE_VBO
	for (int l = 0; l < NumLayers; ++l) {
		renderChunk[l].vboId = vboBuffers[l];
		renderChunk[l].vertexCount = count[l];
		if (count[l] > 0) {
			glBindBuffer2(GL_ARRAY_BUFFER, vboBuffers[l]);
			glBufferData2(GL_ARRAY_BUFFER, (int)mesh[l].size(), mesh[l].data(), GL_STATIC_DRAW);
		}
		renderChunk[l].pos.x = (float)this->x;
		renderChunk[l].pos.y = (float)this->y;
		renderChunk[l].pos.z = (float)this->z;
	}
#endif
	for (int l = 0; l < NumLayers; ++l)
		empty[l] = newEmpty[l];
	_empty = newAllEmpty;
	skyLit = LevelChunk::touchedSky;
	compiled = true;
}
#endif

void Chunk::rebuildImpl(Tesselator& tArg, bool cpuOnly)
{
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
#ifdef USE_VBO
	if (g_modernLighting) { rebuildTwoPass(tArg, cpuOnly); return; }
#endif
#endif
	updates++;

	int x0 = x;
	int y0 = y;
	int z0 = z;
	int x1 = x + xs;
	int y1 = y + ys;
	int z1 = z + zs;
	bool newEmpty[NumLayers] = {true, true, true};
	bool newAllEmpty = true;

	LevelChunk::touchedSky = false;

	int r = 1;
	Region region(level, x0 - r, y0 - r, z0 - r, x1 + r, y1 + r, z1 + r);
	TileRenderer tileRenderer(&region);
	if (cpuOnly) {
		tileRenderer.setTesselator(&tArg);
	}

	bool doRenderLayer[NumLayers] = {true, false, false};
	for (int l = 0; l < NumLayers; l++) {
		if (!doRenderLayer[l]) continue;
		bool renderNextLayer = false;
		bool rendered = false;

		bool started = false;
		int cindex = -1;

		for (int y = y0; y < y1; y++) {
			for (int z = z0; z < z1; z++) {
				for (int x = x0; x < x1; x++) {
					++cindex;
					int tileId = region.getTile(x, y, z);
					if (tileId > 0) {
						if (!started) {
							started = true;

#ifndef USE_VBO
							if (!cpuOnly) {
								glNewList(lists + l, GL_COMPILE);
								glPushMatrix2();
								translateToPos();
								float ss = 1.000001f;
								glTranslatef2(-zs / 2.0f, -ys / 2.0f, -zs / 2.0f);
								glScalef2(ss, ss, ss);
								glTranslatef2(zs / 2.0f, ys / 2.0f, zs / 2.0f);
							}
#endif
							tArg.begin();
							tArg.offset((float)-originX, 0.0f, (float)-originZ);
						}

						Tile* tile = Tile::tiles[tileId];
						int renderLayer = tile->getRenderLayer();
						if (tile == (Tile*)Tile::grass) {
							if (l == LAYER_ALPHATEST) {
								rendered |= tileRenderer.tesselateGrassOverlay(x, y, z);
							} else if (l < LAYER_ALPHATEST) {
								renderNextLayer = true;
								doRenderLayer[LAYER_ALPHATEST] = true;
							}
						}

						if (renderLayer > l) {
							renderNextLayer = true;
							doRenderLayer[renderLayer] = true;
						} else if (renderLayer == l) {
							rendered |= tileRenderer.tesselateInWorld(tile, x, y, z);
						}
					}
				}
			}
		}

		if (started) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
			if (cpuOnly) {
				tArg.endToCPU(_cpuMesh[l], _cpuVertexCount[l]);
			} else {
#ifdef USE_VBO
				renderChunk[l] = tArg.end(true, vboBuffers[l]);
				renderChunk[l].pos.x = (float)this->x;
				renderChunk[l].pos.y = (float)this->y;
				renderChunk[l].pos.z = (float)this->z;
#else
				tArg.end(false, -1);
				glPopMatrix2();
				glEndList();
#endif
			}
#else  // !desktop
#ifdef USE_VBO
			renderChunk[l] = tArg.end(true, vboBuffers[l]);
			renderChunk[l].pos.x = (float)this->x;
			renderChunk[l].pos.y = (float)this->y;
			renderChunk[l].pos.z = (float)this->z;
#else
			tArg.end(false, -1);
			glPopMatrix2();
			glEndList();
#endif
#endif  // desktop
			tArg.offset(0, 0, 0);
		} else {
			rendered = false;
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
			if (cpuOnly) {
				_cpuMesh[l].clear();
				_cpuVertexCount[l] = 0;
			}
#endif
		}
		if (rendered) {
			newEmpty[l] = false;
			newAllEmpty = false;
		}
		if (!renderNextLayer) break;
	}

#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	if (cpuOnly) {
		for (int l = 0; l < NumLayers; ++l)
			_cpuEmpty[l] = newEmpty[l];
		_cpuAllEmpty = newAllEmpty;
		_cpuSkyLit = LevelChunk::touchedSky;
		_cpuCompiled = true;
	} else {
#endif
		for (int l = 0; l < NumLayers; ++l)
			empty[l] = newEmpty[l];
		_empty = newAllEmpty;
		skyLit = LevelChunk::touchedSky;
		compiled = true;
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	}
#endif
}

void Chunk::rebuild()
{
	if (!dirty) return;
	rebuildImpl(t, false);
}

#if defined(MACOS) || defined(LINUX) || defined(WIN32)
void Chunk::rebuildCPU(Tesselator& tArg)
{
	// Note: dirty flag is NOT checked here — the caller (mesh thread) already
	// decided this chunk needs work. We reset empty[] then tessellate.
	rebuildImpl(tArg, true);
	_cpuMeshReady.store(true, std::memory_order_release);
}

void Chunk::uploadGPU()
{
#ifdef USE_VBO
	for (int l = 0; l < NumLayers; l++) {
		if (_cpuMesh[l].empty()) {
			renderChunk[l].vboId = vboBuffers[l];
			renderChunk[l].vertexCount = 0;
			continue;
		}

		int bytes = (int)_cpuMesh[l].size();
		int access = GL_STATIC_DRAW;
		glBindBuffer2(GL_ARRAY_BUFFER, vboBuffers[l]);
		glBufferData2(GL_ARRAY_BUFFER, bytes, _cpuMesh[l].data(), access);

		renderChunk[l].vboId     = vboBuffers[l];
		renderChunk[l].vertexCount = _cpuVertexCount[l];
		renderChunk[l].pos.x = (float)this->x;
		renderChunk[l].pos.y = (float)this->y;
		renderChunk[l].pos.z = (float)this->z;

		// Release CPU memory after upload
		_cpuMesh[l].clear();
	}
	for (int l = 0; l < NumLayers; ++l)
		empty[l] = _cpuEmpty[l];
	_empty = _cpuAllEmpty;
	skyLit = _cpuSkyLit;
	compiled = _cpuCompiled;
#endif
	_cpuMeshReady.store(false, std::memory_order_release);
	_inFlight.store(false, std::memory_order_release);
}
#endif

float Chunk::distanceToSqr( const Entity* player ) const
{
	float xd = (float) (player->x - xm);
	float yd = (float) (player->y - ym);
	float zd = (float) (player->z - zm);
	return xd * xd + yd * yd + zd * zd;
}

float Chunk::squishedDistanceToSqr( const Entity* player ) const
{
	float xd = (float) (player->x - xm);
	float yd = (float) (player->y - ym) * 2;
	float zd = (float) (player->z - zm);
	return xd * xd + yd * yd + zd * zd;
}

void Chunk::reset()
{
	for (int i = 0; i < NumLayers; i++) {
		empty[i] = true;
	}
	visible = false;
	compiled = false;
    _empty = true;
}

int Chunk::getList( int layer )
{
	if (!visible) return -1;
	if (!empty[layer]) return lists + layer;
	return -1;
}

RenderChunk& Chunk::getRenderChunk( int layer )
{
	return renderChunk[layer];
}

int Chunk::getAllLists( int displayLists[], int p, int layer )
{
	if (!visible) return p;
	if (!empty[layer]) displayLists[p++] = (lists + layer);
	return p;
}

void Chunk::cull( Culler* culler )
{
	// bb is baked in absolute world coordinates (see Chunk::setPos below);
	// the culler's xOff/yOff/zOff are origin-relative (see the comment on
	// Chunk::originX), so shift into that same frame before testing -
	// otherwise this compares mismatched coordinate spaces far from spawn.
	AABB localBB(bb.x0 - originX, bb.y0, bb.z0 - originZ, bb.x1 - originX, bb.y1, bb.z1 - originZ);
	visible = culler->isVisible(localBB);
}

void Chunk::renderBB()
{
	//glCallList(lists + 2);
}

bool Chunk::isEmpty()
{
	return compiled && _empty;//empty[0] && empty[1] && empty[2];
//	if (!compiled) return false;
//	return empty[0] && empty[1];
}

void Chunk::setDirty()
{
	dirty = true;
}

void Chunk::setClean()
{
	dirty = false;
	queued = false;
}

bool Chunk::isDirty()
{
	return dirty;
}

void Chunk::resetUpdates()
{
	updates = 0;
	//swRebuild.reset();
}
