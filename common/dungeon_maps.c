
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "dwr_types.h"
#include "dwr.h"
#include "patch.h"
#include "mt64.h"

#define MAP_COUNT (ERDRICKS_CAVE_2 + 1)
#define WARP_COUNT 51

/**
 * Whether or not the given map contains roof data. Some of the dungeon maps
 * contain roof data in the MSB of the tile data.
 *
 * @param map The map number
 *
 * @return A boolean indicating whether this map can contain roof data.
 */
static BOOL contains_roof_data(dw_map_index map)
{
    switch(map) {
        case NO_MAP:
        case OVERWORLD:
        case CHARLOCK:
        case HAUKSNESS:
        case TANTEGEL:
        case TANTEGEL_THRONE_ROOM:
        case CHARLOCK_THRONE_ROOM:
        case KOL:
        case BRECCONARY:
        case GARINHAM:
        case CANTLIN:
        case RIMULDAR:
            return FALSE;
        case TANTEGEL_BASEMENT:
        case NORTHERN_SHRINE:
        case SOUTHERN_SHRINE:
        case CHARLOCK_CAVE_1:
        case CHARLOCK_CAVE_2:
        case CHARLOCK_CAVE_3:
        case CHARLOCK_CAVE_4:
        case CHARLOCK_CAVE_5:
        case CHARLOCK_CAVE_6:
        case SWAMP_CAVE:
        case MOUNTAIN_CAVE:
        case MOUNTAIN_CAVE_2:
        case GARINS_GRAVE_1:
        case GARINS_GRAVE_2:
        case GARINS_GRAVE_3:
        case GARINS_GRAVE_4:
        case ERDRICKS_CAVE:
        case ERDRICKS_CAVE_2:
        default:
                return TRUE;
    }
}

/**
 * Sets a single tile in a town or dungeon to the specified tile. You should
 * be sure to check is_dungeon_tileset() to ensure you are using the correct
 * tileset, as they differ between dungeons and towns.
 *
 * @param rom The rom struct.
 * @param town The town or dungeon index.
 * @param x The X coordinate of the tile to change.
 * @param y The Y coordinate of the tile to change.
 * @param tile The new tile.
 */
void set_dungeon_tile(dw_rom *rom, dw_map_index town, uint8_t x,
        uint8_t y, uint8_t tile)
{
    BOOL roof_data;
    uint8_t oldval;
    size_t offset = (size_t)y * (rom->map.meta[town].width+1) + x;
    size_t data_addr = ((*(uint16_t*)(&rom->map.meta[town].pointer)) & 0x7fff) +
        offset/2;

    if (x > rom->map.meta[town].width || y > rom->map.meta[town].height) {
        printf("Map index (%d, %d) out of bounds, skipping tile setting...\n",
                x, y);
        printf("Map: %d, Width: %d, Height: %d\n", town, 
                rom->map.meta[town].width, rom->map.meta[town].height);
        printf("This is a bug.\n");
        return;
    }

    /* Preserve the MSB for some maps, as they contain roof data for towns. */
    roof_data = contains_roof_data(town);
    if (roof_data && (tile & 8)) {
        printf("Invalid tile %d for map number %d\n", tile, town);
        printf("This is a bug.\n");
        tile &= 7;
    }
    oldval = rom->content[data_addr];
    if (offset % 2) {
        if (roof_data) {
            rom->content[data_addr] &= 0xf8;
        } else {
            rom->content[data_addr] &= 0xf0;
        }
        rom->content[data_addr] |= tile;
    } else {
        if (roof_data) {
            rom->content[data_addr] &= 0x8f;
        } else {
            rom->content[data_addr] &= 0x0f;
        }
        rom->content[data_addr] |= tile << 4;
    }
}

/**
 * Gets the value of a single tile in a town or dungeon You should
 * be sure to check is_dungeon_tileset() to ensure you are using the correct
 * tileset, as they differ between dungeons and towns.
 *
 * @param rom The rom struct.
 * @param town The town or dungeon index.
 * @param x The X coordinate of the tile to change.
 * @param y The Y coordinate of the tile to change.
 *
 * @return The value of the given tile
 */
dw_dungeon_tile get_dungeon_tile(dw_rom *rom, dw_map_index town, uint8_t x,
        uint8_t y)
{
    size_t offset = (size_t)y * (rom->map.meta[town].width+1) + x;
    size_t data_addr = ((*(uint16_t*)(&rom->map.meta[town].pointer)) & 0x7fff) +
        offset/2;
    uint8_t tile;

    if (offset % 2) {
        tile = rom->content[data_addr] & 0x0f;
    } else {
        tile = rom->content[data_addr] >> 4;
    }

    if (contains_roof_data(town)) {
        tile &= 0x7;
    }

    return (dw_dungeon_tile)tile;
}

#define ROTATE_90(x)  ((x & 0x3) == 1)
#define ROTATE_180(x) ((x & 0x3) == 2)
#define ROTATE_270(x) ((x & 0x3) == 3)
#define MIRROR_V(x)   (x & 0x4)
#define MIRROR_H(x)   (x & 0x8)

/**
 * Rotates any warps that may appear in a dungeon. Really only applies to 
 * swamp cave
 *
 * @param rom The rom struct
 * @param map_index The index of the map being rotated
 * @param rotatemirror Bits to indicate the rotation to be applied
 */
static void rotate_warps(dw_rom *rom, dw_map_index map_index,
        uint8_t rotatemirror)
{
    size_t i;
    uint8_t x, y, tmp;
    dw_warp *warp;
    const dw_map_meta *meta = &rom->map.meta[map_index];
    const size_t warp_count = (rom->map.warps_to - rom->map.warps_from) * 2;

    for(i = 0; i < warp_count; i++) {
        warp = &rom->map.warps_from[i];
        if (warp->map == map_index) {
            x = warp->x;
            y = warp->y;
            if (MIRROR_V(rotatemirror))
                x = meta->width - x;
            if (MIRROR_H(rotatemirror))
                y = meta->height - y;
            if (ROTATE_90(rotatemirror)) {
                tmp = x;
                x = meta->height - y;
                y = tmp;
            }
            if (ROTATE_180(rotatemirror)) {
                x = meta->width - x;
                y = meta->height - y;
            }
            if (ROTATE_270(rotatemirror)) {
                tmp = x;
                x = y;
                y = meta->width - tmp;
            }
            warp->x = x;
            warp->y = y;
        }
    }
}

/**
 * Applies a rotation to a single point on a map.
 *
 * @param meta The metadata of the map, as it was before the rotation
 * @param rotatemirror Bits to indicate the rotation to be applied
 * @param px The X coordinate, updated in place
 * @param py The Y coordinate, updated in place
 */
static void rotate_point(const dw_map_meta *meta, uint8_t rotatemirror,
        uint8_t *px, uint8_t *py)
{
    uint8_t x = *px, y = *py, tmp;

    if (MIRROR_V(rotatemirror))
        x = meta->width - x;
    if (MIRROR_H(rotatemirror))
        y = meta->height - y;
    if (ROTATE_90(rotatemirror)) {
        tmp = x;
        x = meta->height - y;
        y = tmp;
    }
    if (ROTATE_180(rotatemirror)) {
        x = meta->width - x;
        y = meta->height - y;
    }
    if (ROTATE_270(rotatemirror)) {
        tmp = x;
        x = y;
        y = meta->width - tmp;
    }
    *px = x;
    *py = y;
}

/**
 * Rotates any chests that may appear in a dungeon.
 *
 * @param rom The rom struct
 * @param map_index The index of the map being rotated
 * @param rotatemirror Bits to indicate the rotation to be applied
 */
static void rotate_chest_positions(dw_rom *rom, dw_map_index map_index,
        uint8_t rotatemirror)
{
    size_t i;
    dw_chest *chest;
    const dw_map_meta *meta = &rom->map.meta[map_index];

    for(i = 0; i < CHEST_COUNT; i++) {
        chest = &rom->chests[i];
        if (chest->map == map_index) {
            rotate_point(meta, rotatemirror, &chest->x, &chest->y);
        }
    }
}

/**
 * Rotates the forced encounter in swamp cave
 *
 * @param rom The rom struct
 * @param rotatemirror Bits to indicate the rotation to be applied
 */
static void rotate_forced_encounter(dw_rom *rom, uint8_t rotatemirror)
{
    uint8_t x, y, tmp;
    const dw_map_meta *meta = &rom->map.meta[SWAMP_CAVE];

    x = rom->spike_table->x[1];
    y = rom->spike_table->y[1];
    if (MIRROR_V(rotatemirror)) {
        x = meta->width - x;
    }
    if (MIRROR_H(rotatemirror)) {
        y = meta->height - y;
    }
    if (ROTATE_90(rotatemirror)) {
        tmp = x;
        x = meta->height - y;
        y = tmp;
    }
    if (ROTATE_180(rotatemirror)) {
        x = meta->width - x;
        y = meta->height - y;
    }
    if (ROTATE_270(rotatemirror)) {
        tmp = x;
        x = y;
        y = meta->width - tmp;
    }
    rom->spike_table->x[1] = x;
    rom->spike_table->y[1] = y;
}

/**
 * Groups the maps by whether the player can go between them without crossing
 * the overworld. The stairs are read from the warps because the cave entrances
 * are shuffled: any cave may be below Tantegel or Garinham.
 *
 * @param rom The rom struct
 * @param groups Filled with a group number for each map. Maps with the same
 *      number are connected.
 */
static void find_map_groups(dw_rom *rom, uint8_t *groups)
{
    size_t i, j;
    uint8_t from, to, old;

    for (i=0; i < MAP_COUNT; i++) {
        groups[i] = i;
    }
    for (i=0; i < WARP_COUNT; i++) {
        from = rom->map.warps_from[i].map;
        to = rom->map.warps_to[i].map;
        if (from <= OVERWORLD || to <= OVERWORLD || from >= MAP_COUNT
                || to >= MAP_COUNT)
            continue;
        old = groups[to];
        for (j=0; j < MAP_COUNT; j++) {
            if (groups[j] == old)
                groups[j] = groups[from];
        }
    }
}

/**
 * Checks whether opening a chest on one map can hide a chest with the same
 * coordinates on another. The game remembers opened chests by coordinates only,
 * not by map, until the overworld is loaded.
 *
 * Dying takes the player to Tantegel without loading the overworld, so the maps
 * connected to Tantegel are checked against every map. The throne room itself
 * only matters to the maps connected to it, because its chests are always
 * marked as opened on the way back in.
 *
 * @param groups The groups from find_map_groups()
 * @param a The first map
 * @param b The second map
 *
 * @return TRUE if the maps can't have chests on the same coordinates.
 */
static BOOL chests_can_conflict(const uint8_t *groups, uint8_t a, uint8_t b)
{
    if (a >= MAP_COUNT || b >= MAP_COUNT || a == b)
        return FALSE;
    if (groups[a] == groups[b])
        return TRUE;
    if (a == TANTEGEL_THRONE_ROOM || b == TANTEGEL_THRONE_ROOM)
        return FALSE;
    return groups[a] == groups[TANTEGEL] || groups[b] == groups[TANTEGEL];
}

/**
 * Checks whether a dungeon's rotation makes one of its chests conflict with a
 * chest on another map, or puts one at (0, 0). The game's list of opened chests
 * uses (0, 0) for its empty slots, so a chest there always looks opened and its
 * item can't be taken.
 *
 * @param rom The rom struct
 * @param groups The groups from find_map_groups()
 * @param maps The maps being rotated
 * @param rotations The rotation of each map, chosen up to and including index
 * @param index The index in maps of the map to check. Maps after this one don't
 *      have a rotation yet, so they are skipped and checked on their own turn.
 * @param count The number of maps being rotated
 *
 * @return TRUE if the rotation can't be used.
 */
static BOOL rotation_conflicts(dw_rom *rom, const uint8_t *groups,
        const dw_map_index *maps, const uint8_t *rotations, size_t index,
        size_t count)
{
    size_t i, j, k;
    uint8_t x, y, other_x, other_y;
    const dw_map_index map = maps[index];
    const dw_chest *chest, *other;

    for (i=0; i < CHEST_COUNT; i++) {
        chest = &rom->chests[i];
        if (chest->map != map)
            continue;
        x = chest->x;
        y = chest->y;
        rotate_point(&rom->map.meta[map], rotations[index], &x, &y);
        if (!x && !y)
            return TRUE;

        for (j=0; j < CHEST_COUNT; j++) {
            other = &rom->chests[j];
            if (!chests_can_conflict(groups, map, other->map))
                continue;
            for (k=0; k < count && maps[k] != other->map; k++);
            if (k < count && k > index)
                continue;
            other_x = other->x;
            other_y = other->y;
            if (k < count)
                rotate_point(&rom->map.meta[other->map], rotations[k],
                        &other_x, &other_y);
            if (x == other_x && y == other_y)
                return TRUE;
        }
    }
    return FALSE;
}

/**
 * Changes the rotations as needed so that no chests conflict or land on (0, 0).
 * Each map keeps the rotation it has if possible, otherwise the next one that
 * works is used. If none work for a map, it is moved to the front so it gets the
 * first pick, and everything starts over.
 *
 * @param rom The rom struct
 * @param maps The maps being rotated, which may be reordered
 * @param rotations The rotation of each map, reordered along with maps
 * @param count The number of maps being rotated
 *
 * @return TRUE if there are no conflicts. If FALSE, no rotation was changed.
 */
static BOOL resolve_rotations(dw_rom *rom, dw_map_index *maps,
        uint8_t *rotations, size_t count)
{
    size_t i, j;
    int attempt;
    dw_map_index map;
    uint8_t rotation, resolved[MAP_COUNT], groups[MAP_COUNT];

    find_map_groups(rom, groups);

    for (attempt=0; attempt < 100; attempt++) {
        for (i=0; i < count; i++) {
            for (j=0; j < 16; j++) {
                resolved[i] = (rotations[i] + j) & 0xf;
                if (!rotation_conflicts(rom, groups, maps, resolved, i,
                            count))
                    break;
            }
            if (j == 16)
                break;
        }
        if (i == count) {
            memcpy(rotations, resolved, count);
            return TRUE;
        }
        map = maps[i];
        rotation = rotations[i];
        for (; i > 0; i--) {
            maps[i] = maps[i-1];
            rotations[i] = rotations[i-1];
        }
        maps[0] = map;
        rotations[0] = rotation;
    }
    return FALSE;
}

/**
 * Rotates a dungeon.
 *
 * @param rom The rom struct
 * @param map_index The index of the map being rotated
 * @param rotatemirror Bits to indicate the rotation to be applied
 */
static void rotate_mirror_map(dw_rom *rom, dw_map_index map_index,
        uint8_t rotatemirror)
{
    dw_map_meta *meta = &rom->map.meta[map_index];
    const uint8_t width = meta->width+1, height = meta->height+1;
    const size_t bufsize = width * height;
    size_t i, x, y;
    uint8_t *buf, *mirroredvbuf, *mirroredhbuf, *rotatedbuf;

    if (!rotatemirror)
        return;

    buf = calloc(bufsize, 1);
    for (y=0; y < height; y++) {
        for (x=0; x < width; x++) {
            buf[y * width + x] = get_dungeon_tile(rom, map_index, x, y);
        }
    }
    // MIRRORING
    if (MIRROR_V(rotatemirror)) { // mirror on vertical axis
        mirroredvbuf = calloc(bufsize, 1);
        for (i = 0; i < bufsize; i++) {
            x = width - 1 - (i % width);
            y = i / width;
            mirroredvbuf[i] = buf[y * width + x];
        }
        free(buf);
    } else {
        mirroredvbuf = buf;
    }

    if (MIRROR_H(rotatemirror)) { // mirror on horizontal axis
        mirroredhbuf = calloc(bufsize, 1);
        for (i = 0; i < bufsize; i++) {
            x = i % width;
            y = height - 1 - (i / width);
            mirroredhbuf[i] = mirroredvbuf[y * width + x];
        }
        free(mirroredvbuf); 
    } else {
        mirroredhbuf = mirroredvbuf;
    }

    // ROTATION
    if (!(rotatemirror & 0x3)) {
        rotatedbuf = mirroredhbuf;
    } else {
        size_t newx, newy, newi;
        rotatedbuf = calloc(bufsize, 1);
        if (ROTATE_90(rotatemirror)) { // rotate 90 degrees clockwise
            for (i = 0; i < bufsize; i++) {
                x = i / height;
                y = height - 1 - (i % height);
                rotatedbuf[i] = mirroredhbuf[y * width + x];
            }
        } else if (ROTATE_180(rotatemirror)) { // rotate 180 degrees clockwise
            for (i = 0; i < bufsize; i++) {
                rotatedbuf[i] = mirroredhbuf[bufsize - 1 - i];
            }
        } else if (ROTATE_270(rotatemirror)) { // rotate 270 degrees clockwise
            for (i = 0; i < bufsize; i++) {
                x = width - 1 - (i / height);
                y = i % height;
                rotatedbuf[i] = mirroredhbuf[y * width + x];
            }
        }
        free(mirroredhbuf);
    }
    rotate_warps(rom, map_index, rotatemirror);
    rotate_chest_positions(rom, map_index, rotatemirror);
    if (map_index == SWAMP_CAVE) {
        rotate_forced_encounter(rom, rotatemirror);
    }


    if (rotatemirror & 1) { // rotated 90 or 270, swap w & h
        x = meta->height;
        meta->height = meta->width;
        meta->width = x;
    }

    for (y=0; y <= meta->height; y++) {
        for (x=0; x <= meta->width; x++) {
            set_dungeon_tile(rom, map_index, x, y,
                    rotatedbuf[y * (meta->width+1) + x]);
        }
    }

    free(rotatedbuf);
}

/**
 * Rotates all dungeons randomly
 *
 * @param rom The rom struct
 */
void rotate_dungeons(dw_rom *rom)
{
    size_t i;
    dw_map_index to_rotate[] = {
//         OVERWORLD,
//         CHARLOCK,
//         HAUKSNESS,
//         TANTEGEL,
//         TANTEGEL_THRONE_ROOM,
//         CHARLOCK_THRONE_ROOM,
//         KOL,
//         BRECCONARY,
//         GARINHAM,
//         CANTLIN,
//         RIMULDAR,
//         TANTEGEL_BASEMENT,
//         NORTHERN_SHRINE,
//         SOUTHERN_SHRINE,

        CHARLOCK_CAVE_1,
        CHARLOCK_CAVE_2,
        CHARLOCK_CAVE_3,
        CHARLOCK_CAVE_4,
        CHARLOCK_CAVE_5,
        CHARLOCK_CAVE_6,
        SWAMP_CAVE,
        MOUNTAIN_CAVE,
        MOUNTAIN_CAVE_2,
        GARINS_GRAVE_1,
        GARINS_GRAVE_2,
        GARINS_GRAVE_3,
        GARINS_GRAVE_4,
        ERDRICKS_CAVE,
        ERDRICKS_CAVE_2,
    };
    const size_t count = sizeof(to_rotate) / sizeof(dw_map_index);
    uint8_t rotations[sizeof(to_rotate) / sizeof(dw_map_index)];

    if (ROTATE_DUNGEONS(rom)) {
        printf("Rotating and mirroring dungeons...\n");

        for (i=0; i < count; i++) {
            rotations[i] = mt_rand(0, 15);
        }
        if (!resolve_rotations(rom, to_rotate, rotations, count)) {
            /* this should never happen, but just in case */
            printf("Unable to avoid all chest conflicts...\n");
        }
        for (i=0; i < count; i++) {
            rotate_mirror_map(rom, to_rotate[i], rotations[i]);
        }
    }
}

