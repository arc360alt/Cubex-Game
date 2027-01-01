#ifndef NET_MINECRAFT_WORLD_LEVEL__DimensionTravel_H__
#define NET_MINECRAFT_WORLD_LEVEL__DimensionTravel_H__

// Where you come out when you change dimension. Shared by singleplayer
// (Minecraft::travelToDimension, which swaps its one level over) and the
// dedicated server (ServerSideNetworkHandler, which keeps a level per
// dimension and moves the player between them).

#include "Level.h"
#include "LevelConstants.h"
#include "tile/Tile.h"
#include "tile/PortalTile.h"
#include "dimension/Dimension.h"
#include "levelgen/NetherLevelSource.h"
#include "levelgen/EndLevelSource.h"
#include "../entity/Mob.h"
#include "../entity/MobFactory.h"
#include "../entity/player/Player.h"
#include "../../util/Mth.h"
#include <algorithm>

namespace DimensionTravel
{
	inline bool isPortalAt(Level* level, int x, int y, int z) {
		return level->getTile(x, y, z) == Tile::portalTile->id;
	}

	// Nearest nether portal within 16 blocks of (tx, tz); returns the bottom block of its column.
	inline bool findPortal(Level* level, int tx, int tz, int& px, int& py, int& pz) {
		const int R = 16;
		long best = -1;
		for (int x = tx - R; x <= tx + R; ++x)
			for (int z = tz - R; z <= tz + R; ++z)
				for (int y = 1; y < Level::DEPTH - 1; ++y) {
					if (!isPortalAt(level, x, y, z) || isPortalAt(level, x, y - 1, z)) continue;
					long d = (long)(x - tx) * (x - tx) + (long)(z - tz) * (z - tz);
					if (best < 0 || d < best) { best = d; px = x; py = y; pz = z; }
				}
		return best >= 0;
	}

	// Pick a spot near (tx, tz) and build a nether portal there.
	inline void createPortal(Level* level, int tx, int tz, int& px, int& py, int& pz) {
		const bool nether = level->dimension->id == Dimension::NETHER;
		int bestY = -1, bestX = tx, bestZ = tz;
		long best = -1;
		for (int x = tx - 8; x <= tx + 8; ++x)
			for (int z = tz - 8; z <= tz + 8; ++z) {
				// standing spot: solid ground with room for the portal above
				int yTop = nether ? 110 : Level::DEPTH - 8;
				int yMin = nether ? NetherLevelSource::LAVA_LEVEL + 1 : 2;
				for (int y = yTop; y >= yMin; --y) {
					int below = level->getTile(x, y - 1, z);
					if (!Tile::solid[below]) continue;
					bool room = true;
					for (int h = 0; h < 4 && room; ++h)
						for (int a = -1; a <= 2 && room; ++a)
							if (level->getTile(x + a, y + h, z) != 0) room = false;
					if (!room) {
						if (!nether) break; // overworld: only look at the surface
						continue;
					}
					long d = (long)(x - tx) * (x - tx) + (long)(z - tz) * (z - tz);
					if (best < 0 || d < best) { best = d; bestX = x; bestZ = z; bestY = y; }
					break;
				}
			}
		if (bestY < 0) {
			// nowhere suitable: carve a room in place
			bestY = nether ? 70 : std::max(level->getHeightmap(tx, tz), (int)Level::SEA_LEVEL + 1);
		}
		PortalTile::buildPortal(level, bestX, bestY, bestZ, 0);
		px = bestX; py = bestY; pz = bestZ;
	}

	// Through a nether portal from (fromX, fromZ) in one dimension into `level`
	// (already the destination): the matching portal there, made if need be.
	// Returns where to stand.
	inline void netherPortalExit(Level* level, int fromDimension, float fromX, float fromZ, float& x, float& y, float& z) {
		// 1 block in the nether is 8 in the overworld
		const float scale = (level->dimension->id == Dimension::NETHER) ? 1.0f / 8.0f
		                  : (fromDimension == Dimension::NETHER ? 8.0f : 1.0f);
		int tx = Mth::floor(fromX * scale);
		int tz = Mth::floor(fromZ * scale);
		if (!level->isInfinite()) {
			const int maxXZ = CHUNK_CACHE_WIDTH * 16 - 9;
			tx = std::max(8, std::min(tx, maxXZ));
			tz = std::max(8, std::min(tz, maxXZ));
		}
		int px = tx, py = 64, pz = tz;
		if (!findPortal(level, tx, tz, px, py, pz))
			createPortal(level, tx, tz, px, py, pz);
		x = px + 0.5f; y = (float)py; z = pz + 0.5f;
	}

	// Into the End (`level` is the End): onto the arrival platform, with a
	// dragon waiting if it hasn't been beaten yet. Returns where to stand.
	inline void endArrival(Level* level, float& x, float& y, float& z) {
		int px, py, pz;
		EndLevelSource::buildArrivalPlatform(level, px, py, pz);
		x = px + 0.5f; y = (float)py; z = pz + 0.5f;

		bool dragon = false;
		for (unsigned i = 0; i < level->entities.size() && !dragon; ++i)
			if (level->entities[i]->getEntityTypeId() == MobTypes::EnderDragon && !level->entities[i]->removed)
				dragon = true;
		if (!dragon && !EndLevelSource::isFountainOpen(level)) {
			Mob* d = MobFactory::CreateMob(MobTypes::EnderDragon, level);
			if (d) {
				d->moveTo(EndLevelSource::centerX(level) + 0.5f, 90, EndLevelSource::centerZ(level) + 40.5f, 0, 0);
				level->addEntity(d);
			}
		}
	}

	// Out of the End (or dying in another dimension), into the overworld
	// `level`: home to your bed, or the world spawn if you don't have one.
	inline void homeSpot(Level* level, Player* player, float& x, float& y, float& z) {
		Pos p = player->hasRespawnPosition() ? player->getRespawnPosition() : level->getSharedSpawnPos();
		x = p.x + 0.5f; y = p.y + 1.0f; z = p.z + 0.5f;
	}
}

#endif /*NET_MINECRAFT_WORLD_LEVEL__DimensionTravel_H__*/
