#include "Inventory.h"
#include "../../../platform/log.h"
#include "../../item/ItemInstance.h"
#include <cstddef>

void Inventory::copyFrom(const Inventory& other) {
	clearInventory();
	for (size_t i = 0; i < other.items.size(); ++i) {
		if (other.items[i]) {
			items[i] = new ItemInstance(*other.items[i]);
		} else {
			items[i] = NULL;
		}
	}
	selected = other.selected;
	compressLinkedSlotList(0);

	// Debug: print hotbar mapping after load
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
		int mapped = (linkedSlots[i].inventorySlot);
		LOGI("[Inventory] post-load: hotbar slot %d mapped to %d", i, mapped);
	}
	LOGI("[Inventory] post-load: selected slot = %d", selected);

	// If selected slot is unmapped, select first mapped slot or 0
	if (selected < 0 || selected >= MAX_SELECTION_SIZE || linkedSlots[selected].inventorySlot == -1) {
		int found = -1;
		for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
			if (linkedSlots[i].inventorySlot != -1) {
				found = i;
				break;
			}
		}
		if (found != -1) {
			selected = found;
		} else {
			selected = 0;
		}
		LOGI("[Inventory] post-load: selected slot was unmapped, set to %d", selected);
	}
	fillCreativeDefaultsIfEmpty();
}
#include "../../level/material/Material.h"
#include "../../level/tile/QuartzBlockTile.h"
#include "../../level/tile/TreeTile.h"
#include "../../level/tile/StoneSlabTile.h"
#include "../../item/DyePowderItem.h"
#include "../../item/crafting/Recipe.h"
#include "../../item/CoalItem.h"
#include "../../level/tile/SandStoneTile.h"

Inventory::Inventory( Player* player, bool creativeMode, bool skipDefault )
:   super(   36 + Inventory::MAX_SELECTION_SIZE,
			MAX_SELECTION_SIZE,
			ContainerType::INVENTORY,
			creativeMode),
	player(player),
	selected(0)
{
	LOGI("[Inventory] Constructor: this=%p, player=%p, creative=%d, skipDefault=%d", this, player, creativeMode, skipDefault);
	if (!skipDefault) {
		setupDefault();
	}
	compressLinkedSlotList(0);
}
void Inventory::load(ListTag* inventoryList) {
	LOGI("[Inventory] load called: this=%p, player=%p, loading %d items", this, player, inventoryList ? inventoryList->size() : -1);
	if (!inventoryList) {
		clearInventory();
		if (_isCreative) setupDefault();
		return;
	}
	// Delegate to base class: correctly handles MAGIX_VAL=255 sentinel items to restore hotbar links.
	super::load(inventoryList);
	// For creative mode: picker items (slots 45+) are never saved; regenerate them,
	// preserving personal storage (slots 9-44) and hotbar links (slots 0-8) that were just loaded.
	if (_isCreative) {
		std::vector<ItemInstance*> ps(CREATIVE_PERSONAL_SLOTS, NULL);
		LinkedSlot savedLinks[MAX_SELECTION_SIZE];
		for (int i = 0; i < CREATIVE_PERSONAL_SLOTS; ++i) {
			ps[i] = items[MAX_SELECTION_SIZE + i];
			items[MAX_SELECTION_SIZE + i] = NULL;
		}
		for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
			savedLinks[i] = linkedSlots[i];
		setupDefault();
		for (int i = 0; i < CREATIVE_PERSONAL_SLOTS; ++i)
			items[MAX_SELECTION_SIZE + i] = ps[i];
		for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
			linkedSlots[i] = savedLinks[i];
	}
}

Inventory::~Inventory() {
}

ItemInstance* Inventory::getSelected() {
	return getLinked(selected);
}

void Inventory::selectSlot( int slot ) {
	if (slot < MAX_SELECTION_SIZE && slot >= 0)
		selected = slot;
}

bool Inventory::moveToSelectedSlot( int inventorySlot, bool propagate ) {
	return linkSlot(selected, inventorySlot, propagate);
}

int Inventory::getSelectionSize() {
	return MAX_SELECTION_SIZE;
}

void Inventory::setupDefault() {
	clearInventory();
	int Sel[MAX_SELECTION_SIZE] = {0};
	// Sentinel used to reserve personal storage (slots 9-44) during addItem() calls,
	// forcing creative picker items to land at CREATIVE_ITEMS_START (45+).
	static ItemInstance pickerSentinel;

#ifdef DEMO_MODE
	if (_isCreative) {
		if ((int)items.size() < CREATIVE_ITEMS_START) {
			items.resize(CREATIVE_ITEMS_START, NULL);
			numTotalSlots = CREATIVE_ITEMS_START;
		}
		for (int i = MAX_SELECTION_SIZE; i < CREATIVE_ITEMS_START; ++i)
			items[i] = &pickerSentinel;
		Sel[0] = addItem(new ItemInstance(Item::shovel_stone));
		addItem(new ItemInstance(Item::pickAxe_stone));
		addItem(new ItemInstance(Item::hatchet_stone));
		addItem(new ItemInstance((Item*)Item::shears));
		addItem(new ItemInstance(Tile::ladder));
		Sel[3] = addItem(new ItemInstance(Tile::torch));
		addItem(new ItemInstance(Item::door_wood));

		Sel[4] = addItem(new ItemInstance(Tile::stoneBrick));
		Sel[5] = addItem(new ItemInstance(Tile::wood));
		Sel[2] = addItem(new ItemInstance(Tile::redBrick));
		Sel[1] = addItem(new ItemInstance(Tile::dirt));
		addItem(new ItemInstance(Tile::sandStone));
		addItem(new ItemInstance(Tile::gravel));
		addItem(new ItemInstance(Tile::rock));
		addItem(new ItemInstance(Tile::sand));
		//addItem(new ItemInstance(Tile::clay));

		addItem(new ItemInstance(Tile::cloth, 1, 15));
		addItem(new ItemInstance(Tile::cloth, 1, 14));
		addItem(new ItemInstance(Tile::cloth, 1, 13));
		Sel[7] = addItem(new ItemInstance(Tile::cloth, 1, 12));
		addItem(new ItemInstance(Tile::cloth, 1, 11));
		addItem(new ItemInstance(Tile::cloth, 1, 10));
		Sel[8] = addItem(new ItemInstance(Tile::cloth, 1, 9));
		addItem(new ItemInstance(Tile::cloth, 1, 8));
		Sel[6] = addItem(new ItemInstance(Tile::glass));
		addItem(new ItemInstance(Tile::thinGlass));
		addItem(new ItemInstance(Tile::stairs_stone));
        addItem(new ItemInstance(Tile::bookshelf));
        addItem(new ItemInstance(Tile::workBench));
		addItem(new ItemInstance(Tile::chest));
		addItem(new ItemInstance(Tile::furnace));

		addItem(new ItemInstance(((Tile*)Tile::flower)));
		addItem(new ItemInstance(Tile::cactus));

		//
		// Those below are inactive due to demo
		//
		addItem(new ItemInstance(Item::sword_stone));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 0));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 1));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 2));
		addItem(new ItemInstance(Tile::fence));
		addItem(new ItemInstance(Tile::fenceGate));
		addItem(new ItemInstance(Item::reeds));
		addItem(new ItemInstance(((Tile*)Tile::rose)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom2)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom1)));
		addItem(new ItemInstance(Tile::cloth, 1, 7));
		addItem(new ItemInstance(Tile::cloth, 1, 6));
		addItem(new ItemInstance(Tile::cloth, 1, 5));
		addItem(new ItemInstance(Tile::cloth, 1, 4));
		addItem(new ItemInstance(Tile::cloth, 1, 3));
		addItem(new ItemInstance(Tile::stairs_wood));
		addItem(new ItemInstance(Tile::goldBlock));
		addItem(new ItemInstance(Tile::ironBlock));
		addItem(new ItemInstance(Tile::emeraldBlock));
		addItem(new ItemInstance(Tile::lapisBlock));
		addItem(new ItemInstance(Tile::obsidian));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 0));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 1));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 2));
		addItem(new ItemInstance(Tile::stoneSlabHalf));
	} else {
#if defined(WIN32) && !defined(LINUX)
		// Survival
		addItem(new ItemInstance((Item*)Item::shears));
		addItem(new ItemInstance(Tile::redBrick));
		addItem(new ItemInstance(Tile::glass));
#endif
	}
#else
	if (_isCreative) {
		if ((int)items.size() < CREATIVE_ITEMS_START) {
			items.resize(CREATIVE_ITEMS_START, NULL);
			numTotalSlots = CREATIVE_ITEMS_START;
		}
		for (int i = MAX_SELECTION_SIZE; i < CREATIVE_ITEMS_START; ++i)
			items[i] = &pickerSentinel;
		// Blocks
		Sel[1] = addItem(new ItemInstance(Tile::stoneBrick));
		addItem(new ItemInstance(Tile::stoneBrickSmooth, 1, 0));
		addItem(new ItemInstance(Tile::stoneBrickSmooth, 1, 1));
		addItem(new ItemInstance(Tile::stoneBrickSmooth, 1, 2));
		addItem(new ItemInstance(Tile::mossStone));
		Sel[5] =  addItem(new ItemInstance(Tile::wood));
		Sel[2] = addItem(new ItemInstance(Tile::redBrick));

#ifdef RPI
		Sel[3] = addItem(new ItemInstance(Tile::rock));
#else
		Sel[0] = addItem(new ItemInstance(Tile::rock));
#endif
		Sel[4] = addItem(new ItemInstance(Tile::dirt));
		addItem(new ItemInstance(Tile::grass));
		addItem(new ItemInstance(Tile::clay));
		addItem(new ItemInstance(Tile::sandStone, 1, 0));
		addItem(new ItemInstance(Tile::sandStone, 1, 1));
		addItem(new ItemInstance(Tile::sandStone, 1, 2));
		addItem(new ItemInstance(Tile::sand));
		addItem(new ItemInstance(Tile::gravel));
		
		Sel[7] = addItem(new ItemInstance(Tile::treeTrunk, 1, 0));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 1));
		addItem(new ItemInstance(Tile::treeTrunk, 1, 2));
		addItem(new ItemInstance(Tile::netherBrick));
		addItem(new ItemInstance(Tile::netherrack));
		addItem(new ItemInstance(Tile::stairs_stone));
		addItem(new ItemInstance(Tile::stairs_wood));
		Sel[6] = addItem(new ItemInstance(Tile::stairs_brick));
		addItem(new ItemInstance(Tile::stairs_sandStone));
		addItem(new ItemInstance(Tile::stairs_stoneBrickSmooth));
		addItem(new ItemInstance(Tile::stairs_netherBricks));
		addItem(new ItemInstance(Tile::stairs_quartz));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::STONE_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::COBBLESTONE_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::WOOD_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::BRICK_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::SAND_SLAB));
		addItem(new ItemInstance(Tile::stoneSlabHalf, 1, StoneSlabTile::SMOOTHBRICK_SLAB));

		addItem(new ItemInstance(Tile::quartzBlock, 1, QuartzBlockTile::TYPE_DEFAULT));
		addItem(new ItemInstance(Tile::quartzBlock, 1, QuartzBlockTile::TYPE_LINES));
		addItem(new ItemInstance(Tile::quartzBlock, 1, QuartzBlockTile::TYPE_CHISELED));

		
		
		// Ores
		addItem(new ItemInstance(Tile::coalOre));
		addItem(new ItemInstance(Tile::ironOre));
		addItem(new ItemInstance(Tile::goldOre));
		addItem(new ItemInstance(Tile::emeraldOre));
		addItem(new ItemInstance(Tile::lapisOre));
		addItem(new ItemInstance(Tile::redStoneOre));

		addItem(new ItemInstance(Tile::goldBlock));
		addItem(new ItemInstance(Tile::ironBlock));
		addItem(new ItemInstance(Tile::emeraldBlock));
		addItem(new ItemInstance(Tile::lapisBlock));
		addItem(new ItemInstance(Tile::obsidian));
		addItem(new ItemInstance(Tile::snow));
		addItem(new ItemInstance(Tile::glass));
        addItem(new ItemInstance(Tile::lightGem));

		addItem(new ItemInstance(Tile::netherReactor));
		
		addItem(new ItemInstance(Tile::cloth, 1, 0));
		addItem(new ItemInstance(Tile::cloth, 1, 7));
		addItem(new ItemInstance(Tile::cloth, 1, 6));
		addItem(new ItemInstance(Tile::cloth, 1, 5));
		addItem(new ItemInstance(Tile::cloth, 1, 4));
		addItem(new ItemInstance(Tile::cloth, 1, 3));
		addItem(new ItemInstance(Tile::cloth, 1, 2));
		addItem(new ItemInstance(Tile::cloth, 1, 1));

		addItem(new ItemInstance(Tile::cloth, 1, 15));
		addItem(new ItemInstance(Tile::cloth, 1, 14));
		addItem(new ItemInstance(Tile::cloth, 1, 13));
		addItem(new ItemInstance(Tile::cloth, 1, 12));
		addItem(new ItemInstance(Tile::cloth, 1, 11));
		addItem(new ItemInstance(Tile::cloth, 1, 10));
		addItem(new ItemInstance(Tile::cloth, 1, 9));
		addItem(new ItemInstance(Tile::cloth, 1, 8));
		addItem(new ItemInstance(Tile::ladder));
#ifdef RPI
		addItem(new ItemInstance(Tile::torch));
#else
		Sel[3] = addItem(new ItemInstance(Tile::torch));
#endif
		addItem(new ItemInstance(Tile::thinGlass));

		addItem(new ItemInstance(Item::door_wood));
		addItem(new ItemInstance(Item::door_spruce));
		addItem(new ItemInstance(Item::door_birch));
		addItem(new ItemInstance(Tile::trapdoor));
		addItem(new ItemInstance(Tile::fence));
		addItem(new ItemInstance(Tile::fenceGate));

		addItem(new ItemInstance(Item::bed));
		addItem(new ItemInstance(Tile::bookshelf));
		addItem(new ItemInstance(Item::painting));
		addItem(new ItemInstance(Tile::workBench));
		addItem(new ItemInstance(Tile::stonecutterBench));
		addItem(new ItemInstance(Tile::chest));
		addItem(new ItemInstance(Tile::furnace));
		addItem(new ItemInstance(Tile::tnt));

		addItem(new ItemInstance(((Tile*)Tile::flower)));
		addItem(new ItemInstance(((Tile*)Tile::rose)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom1)));
		addItem(new ItemInstance(((Tile*)Tile::mushroom2)));
		addItem(new ItemInstance(Tile::cactus));
		addItem(new ItemInstance(Tile::melon));
		addItem(new ItemInstance(Item::reeds));
		addItem(new ItemInstance(Tile::hayBale));
		Sel[8] = addItem(new ItemInstance(Tile::sapling, 1, 0));
		addItem(new ItemInstance(Tile::sapling, 1, 1));
		addItem(new ItemInstance(Tile::sapling, 1, 2));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 0));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 1));
		addItem(new ItemInstance((Tile*)Tile::leaves, 1, 2));

		addItem(new ItemInstance(Item::seeds_wheat));
		addItem(new ItemInstance(Item::seeds_melon));
		addItem(new ItemInstance(Item::dye_powder, 1, DyePowderItem::WHITE));
		addItem(new ItemInstance(Item::hoe_iron));
#ifdef RPI
		Sel[0] = addItem(new ItemInstance(Item::sword_iron));
#else
		addItem(new ItemInstance(Item::sword_iron));
#endif
		addItem(new ItemInstance(Item::bow));
		addItem(new ItemInstance(Item::sign));
	} else {
#if defined(WIN32) && !defined(LINUX)
		// Survival
		addItem(new ItemInstance(Item::ironIngot, 64));
		addItem(new ItemInstance(Item::ironIngot, 34));
		addItem(new ItemInstance(Tile::stonecutterBench));
		addItem(new ItemInstance(Tile::workBench));
		addItem(new ItemInstance(Tile::furnace));
		addItem(new ItemInstance(Tile::wood, 54));
		addItem(new ItemInstance(Item::stick, 14));
		addItem(new ItemInstance(Item::coal, 31));
		addItem(new ItemInstance(Tile::sand, 6));
		addItem(new ItemInstance(Item::dye_powder, 23, DyePowderItem::PURPLE));
#endif
	}
#endif

	if (_isCreative) {
		auto addTileVariantIfMissing = [this](Tile* tile, int data) {
			if (!tile) return;
			if (getSlot(tile->id, data) >= 0) return;
			addItem(new ItemInstance(tile, 1, data));
		};

		auto addItemVariantIfMissing = [this](Item* item, int data) {
			if (!item) return;
			if (getSlot(item->id, data) >= 0) return;
			addItem(new ItemInstance(item, 1, data));
		};

		// Add any registered tile that isn't already in creative inventory.
		for (int id = 1; id < Tile::NUM_BLOCK_TYPES; ++id) {
			Tile* tile = Tile::tiles[id];
			if (!tile) continue;
			if (tile->category < 0) continue;
			if (getSlot(tile->id, 0) < 0)
				addItem(new ItemInstance(tile));
		}

		// Add any registered item that isn't already in creative inventory.
		for (int id = 256; id < Item::MAX_ITEMS; ++id) {
			Item* item = Item::items[id];
			if (!item) continue;
			if (item->category < 0) continue;
			if (getSlot(item->id, 0) < 0)
				addItem(new ItemInstance(item));
		}

		// Ensure important metadata variants are available.
		for (int d = 0; d < 16; ++d)
			addTileVariantIfMissing(Tile::cloth, d);

		for (int d = 0; d < 3; ++d) {
			addTileVariantIfMissing(Tile::sapling, d);
			addTileVariantIfMissing(Tile::treeTrunk, d);
			addTileVariantIfMissing((Tile*)Tile::leaves, d);
			addTileVariantIfMissing(Tile::sandStone, d);
			addTileVariantIfMissing(Tile::stoneBrickSmooth, d);
			addTileVariantIfMissing(Tile::quartzBlock, d);
		}

		// NOTE: bumped to BIRCH_SLAB (the highest slab aux value currently
		// defined) — this bound needs to track StoneSlabTile's highest
		// TYPE_MASK value by hand any time a new slab variant is added,
		// since it's just a plain data-value loop with no way to
		// introspect "how many slab types exist".
		for (int d = 0; d <= StoneSlabTile::BIRCH_SLAB; ++d)
			addTileVariantIfMissing(Tile::stoneSlabHalf, d);

		for (int d = 0; d < 16; ++d)
			addItemVariantIfMissing(Item::dye_powder, d);
	}

	// Clear sentinels: personal storage (slots 9-44) is now empty, ready for player use.
	// Picker items are already at CREATIVE_ITEMS_START (45+) from the addItem() calls above.
	if (_isCreative) {
		for (int i = MAX_SELECTION_SIZE; i < CREATIVE_ITEMS_START; ++i)
			if (items[i] == &pickerSentinel) items[i] = NULL;
	}

	for (unsigned int i = 0; i < items.size(); ++i) {
		ItemInstance* item = items[i];

		if (i < MAX_SELECTION_SIZE) {
			if (item)
				LOGE("Error: Should not have items on slot %i\n", i);

			items[i] = NULL;
			continue;
		}

		// Only set count=5 for the creative picker area (slot >= CREATIVE_ITEMS_START).
		if (item && _isCreative && (int)i >= CREATIVE_ITEMS_START)
			item->count = 5;
	}

	for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
		linkedSlots[i] = LinkedSlot(Sel[i]);
	}

	//LOGI("Inventory has %d items\n", (int)items.size());
}

void Inventory::clearInventoryWithDefault()
{
	LOGI("[Inventory] clearInventoryWithDefault called: this=%p", this);
	clearInventory();
	setupDefault();
}

void Inventory::setCreativeModeEnabled(bool enabled)
{
	if (_isCreative == enabled)
		return;

	_isCreative = enabled;
	setupDefault();
}

int Inventory::getAttackDamage( Entity* entity )
{
	ItemInstance* item = getSelected();
	if (item != NULL) return item->getAttackDamage(entity);
	return 1;
}

bool Inventory::canDestroy( Tile* tile )
{
	if (tile->material->isAlwaysDestroyable()) return true;

	ItemInstance* item = getSelected();
	if (item != NULL) return item->canDestroySpecial(tile);
	return false;
}

float Inventory::getDestroySpeed( Tile* tile )
{
	ItemInstance* item = getSelected();
	if (item && item->id >= 256) {
		return Item::items[item->id]->getDestroySpeed(NULL, tile);
	}
	return 1.0f;
}

bool Inventory::moveToSelectionSlot( int selectionSlot, int inventorySlot, bool propagate ) {
	return linkSlot(selectionSlot, inventorySlot, propagate);
}

bool Inventory::moveToEmptySelectionSlot( int inventorySlot ) {
	return linkEmptySlot(inventorySlot);
}

void Inventory::giveItemToSelectedSlot(const ItemInstance& item) {
	int hotbarSlot = selected;
	if (hotbarSlot < 0 || hotbarSlot >= MAX_SELECTION_SIZE)
		hotbarSlot = 0;

	int backing = linkedSlots[hotbarSlot].inventorySlot;
	if (backing < numLinkedSlots || backing >= numTotalSlots) {
		int freeSlot = getFreeSlot();
		if (freeSlot < 0) return;
		linkSlot(hotbarSlot, freeSlot, false);
		backing = freeSlot;
	}

	ItemInstance copy(item);
	replaceSlot(backing, &copy);
}

static bool hasItem(const ItemInstance* item) {
	return item && !item->isNull() && item->count > 0;
}

bool Inventory::pinHotbar()
{
	const int first = MAX_SELECTION_SIZE, pin0 = HOTBAR_STORAGE_START;
	const int end = pin0 + MAX_SELECTION_SIZE;
	if (numTotalSlots < end || (int)items.size() < end)
		return false;

	// Creative: a hotbar slot may show one of the picker's items (45 and up);
	// it gets a copy of its own (put in below, once its slot is free).
	ItemInstance fromPicker[MAX_SELECTION_SIZE];
	if (_isCreative) {
		for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
			const int from = linkedSlots[i].inventorySlot;
			if (from >= CREATIVE_ITEMS_START && from < (int)items.size() && hasItem(items[from]))
				fromPicker[i] = *items[from];
		}
	}

	// Only ever swap pointers (never delete), so nothing holding on to an
	// ItemInstance* is left dangling.
	bool claimed[64] = { false };
	bool showsItem[MAX_SELECTION_SIZE] = { false };
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
		const int target = pin0 + i;
		const int from = linkedSlots[i].inventorySlot;
		if (from < first || from >= end || claimed[from] || !hasItem(items[from])) {
			linkedSlots[i].inventorySlot = target;
			continue;
		}
		if (from != target) {
			ItemInstance* tmp = items[target];
			items[target] = items[from];
			items[from] = tmp;
			// later hotbar slots looking at either of the two follow the swap
			for (int j = i + 1; j < MAX_SELECTION_SIZE; ++j) {
				if (linkedSlots[j].inventorySlot == target) linkedSlots[j].inventorySlot = from;
				else if (linkedSlots[j].inventorySlot == from) linkedSlots[j].inventorySlot = target;
			}
		}
		claimed[target] = true;
		showsItem[i] = true;
		linkedSlots[i].inventorySlot = target;
	}

	// An empty hotbar slot's storage may still hold some other item: move it
	// into the main grid, so the hotbar keeps looking the way it did.
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
		const int s = pin0 + i;
		if (showsItem[i] || !hasItem(items[s])) continue;
		for (int m = first; m < pin0; ++m) {
			if (!hasItem(items[m])) {
				ItemInstance* tmp = items[m];
				items[m] = items[s];
				items[s] = tmp;
				break;
			}
		}
	}

	for (int i = 0; i < MAX_SELECTION_SIZE; ++i) {
		if (!hasItem(&fromPicker[i]) || hasItem(items[pin0 + i])) continue;
		replaceSlot(pin0 + i, &fromPicker[i]);
	}
	return true;
}

void Inventory::relinkPinnedHotbar()
{
	if (numTotalSlots < HOTBAR_STORAGE_START + MAX_SELECTION_SIZE)
		return;
	for (int i = 0; i < MAX_SELECTION_SIZE; ++i)
		linkedSlots[i].inventorySlot = HOTBAR_STORAGE_START + i;
}

void Inventory::doDrop( ItemInstance* item, bool randomly )
{
	player->drop(item, randomly);
}

bool Inventory::stillValid(Player* player) {
	if (this->player->removed) return false;
	if (player->distanceToSqr(this->player) > 8 * 8) return false;
	return true;
}

bool Inventory::add( ItemInstance* item ){
	if (_isCreative || player->hasFakeInventory)
		return true;

	return super::add(item);
}

bool Inventory::removeItem( const ItemInstance* samePtr ) {
	if (_isCreative)
		return true;

	for (int i = MAX_SELECTION_SIZE; i < (int)items.size(); ++i) {
		if (items[i] == samePtr) {
			clearSlot(i);
			return true;
		}
	}
	return false;
}
