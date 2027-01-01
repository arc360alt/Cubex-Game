#ifndef _MINECRAFT_WORLD_LEVELCONSTANTS_H_
#define _MINECRAFT_WORLD_LEVELCONSTANTS_H_


// 256 tall: the old 128-block world sits 64 blocks up (sea level 127 now)
// and the bottom 64 layers below it are the deepslate depths
const int LEVEL_HEIGHT = 256;
const int LEVEL_Y_OFFSET = 64;   // how far the old terrain moved up
// block index in a chunk: x << CHUNK_X_SHIFT | z << CHUNK_Z_SHIFT | y
const int CHUNK_Z_SHIFT = 8;
const int CHUNK_X_SHIFT = 12;
const int CHUNK_SECTIONS = LEVEL_HEIGHT / 16;   // 16-block sections per column
const int CHUNK_CACHE_WIDTH = 16; // in chunks
const int CHUNK_WIDTH = 16; // in blocks
const int CHUNK_DEPTH = 16;
const int LEVEL_WIDTH = CHUNK_CACHE_WIDTH * CHUNK_WIDTH;
const int LEVEL_DEPTH = CHUNK_CACHE_WIDTH * CHUNK_DEPTH;
const int CHUNK_COLUMNS = CHUNK_WIDTH * CHUNK_DEPTH;
const int CHUNK_BLOCK_COUNT = CHUNK_COLUMNS * LEVEL_HEIGHT;

#endif
