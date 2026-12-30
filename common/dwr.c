
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <assert.h>
#include <time.h>

#include "dwr.h"
#include "patch.h"
#include "chaos.h"
#include "map.h"
#include "dungeon_maps.h"
#include "stair_shuffle.h"
#include "chests.h"
#include "spoiler.h"
#include "challenge.h"
#include "crc64.h"
#include "mt64.h"
#include "polyfit.h"
#include "base32.h"
#include "sprites.h"
#include "expansion.h"
#include "credit_music.h"

/* The [ and ] are actually opening/closing quotes. The / is .'. = is .. */
const char alphabet[] = "0123456789abcdefghijklmnopqrstuvwxyz"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ[]'*>_:=_.,-_?!;)(``/'___________ \n";

const char title_alphabet[] = "0123456789__________________________"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ__________________________________!.c-     ";

/**
 * Returns the version number. Mosltly for use with emscripten.
 *
 * @return The version number
 */
const char *version()
{
    return VERSION;
}

/**
 * A function to be passed to qsort for sorting uint8_t arrays
 *
 * @param a The first item to compare
 * @param b The second item to compare
 * @return An integer indicating the relationship between the 2 numbers. 0
 *      indicates equality, a negative number indicates b > a, and a positive
 *      number indicates b < a
 */
static int compare(const void *a, const void *b)
{
    return *(uint8_t*)a - *(uint8_t*)b;
}

/**
 * Updates the "maybe" flags to be either on or off
 *
 */
static void update_flags(dw_rom *rom)
{
    size_t i;
    uint8_t tmp;

    /* Bytes 13 and 14 do not contain maybe flags. */
    for (i=0; i < 13; i++) {
        rom->flags[i] |= (rom->flags[i] >> 1) & 0x55 & mt_rand(0, 0xff);
        rom->flags[i] &= 0x55;
    }
    /* The bytes past the original 15 draw a random number only when one of
     * their options is left to the seed. A draw shifts every later one, so
     * drawing for all of them would change the game that every existing seed
     * and flag string makes. */
    for (i=FLAG_BYTES_ORIGINAL; i < FLAG_BYTES; i++) {
        if (rom->flags[i] & 0xaa)
            rom->flags[i] |= (rom->flags[i] >> 1) & 0x55 & mt_rand(0, 0xff);
        rom->flags[i] &= 0x55;
    }
    if (RANDOM_MAP_SIZE(rom) == 0xc0) {
        rom->flags[13] &= 0x3f;
        rom->flags[13] |= mt_rand(0, 2) << 6;
    }
    /* Hard Mode is a setting of Stair Shuffle (user, 2026-11-25): it applies
     * only when the stairs are shuffled. Once the random options have rolled,
     * a Stair Shuffle that is off - or rolled off - turns it off too, so it
     * never shuffles the stairs on its own. */
    if (!STAIR_SHUFFLE(rom))
        rom->flags[12] &= ~0xc0;
    /* Open Charlock takes the Rainbow Drop out of the game, so there would be
     * nothing to use at the bridge. It wins, also when it was rolled. */
    if (OPEN_CHARLOCK(rom))
        rom->flags[15] &= ~0xc0;
}

/**
 * Initializes the dw_rom struct
 *
 * @param rom An uninitialized dw_rom
 * @param input_file The file to read the rom data from
 * @param flags The flags received from the user.
 * @return A boolean indicating whether initialization was sucessful
 */
static BOOL dwr_init(dw_rom *rom, const char *input_file, char *flags)
{
    FILE *input;
    int read;

    rom->header = malloc(ROM_SIZE);
    memset(rom->header, 0xff, ROM_SIZE);
    rom->expansion = (uint8_t*)malloc(0x10000);
    memset(rom->expansion, 0xff, 0x10000);

    input = fopen(input_file, "rb");
    if (!input) {
        fprintf(stderr, "Unable to open ROM file '%s'", input_file);
        return FALSE;
    }
    read = fread(rom->header, 1, ROM_SIZE, input);
    if (read < ROM_SIZE) {
        fprintf(stderr, "File '%s' is too small and may be corrupt, aborting.",
                input_file);
        fclose(input);
        return FALSE;
    }
    fclose(input);

    rom->content = &rom->header[0x10];
    strncpy((char *)rom->flags_encoded, flags, FLAG_CHARS);
    rom->flags_encoded[FLAG_CHARS] = '\0'; /* Make sure it's null terminated */
    rom->map.flags = rom->flags;
    memset(rom->flags, 0, sizeof(rom->flags));
    base32_decode(rom->flags_encoded, rom->flags);
    update_flags(rom);

    rom->map.chest_access = rom->chest_access;
    /* subtract 0x9d5d from these pointers */
    rom->map.pointers = (uint16_t*)&rom->content[0x2653];
    rom->map.encoded = &rom->content[0x1d5d];
    rom->map.meta = (dw_map_meta*)&rom->content[0x1a];
    rom->map.warps_from = (dw_warp*)&rom->content[0xf3c8];
    rom->map.warps_to   = (dw_warp*)&rom->content[0xf461];
    rom->map.love_calc = (dw_love_calc*)&rom->content[0xdf3b];
    rom->map.return_point = (dw_return_point*)&rom->content[0xdb01];
    rom->map.rainbow_drop = (dw_rainbow_drop*)&rom->content[0xde8b];
    rom->map.rainbow_bridge = (dw_rainbow_drop*)&rom->content[0x2c3b];
    rom->stats = (dw_stats*)&rom->content[0x60cd];
    rom->mp_reqs = &rom->content[0x1d53];
    rom->xp_reqs = (uint16_t*)&rom->content[0xf35b];
    rom->enemies = (dw_enemy*)&rom->content[0x5e4b];
    rom->zones = &rom->content[0xf54f];
    rom->zone_layout = &rom->content[0xf522];
    rom->chests = (dw_chest*)&rom->content[0x5dcd];
    rom->spike_table = (dwr_spike_table*)&rom->content[0xcd7a];
    rom->search_table = (dwr_search_table*)&rom->content[0xe136];
    rom->repel_table = &rom->content[0xf4fa];
    rom->weapon_shops = &rom->content[0x1991];
    rom->weapon_prices = (uint16_t*)&rom->content[0x1947];
    rom->weapon_price_display = (uint16_t*)&rom->content[0x7e10];
    rom->music = &rom->content[0x31af];
    rom->title_text = &rom->content[0x3f26];

    map_decode(&rom->map);
    return TRUE;
}

/**
 * Converts an ASCII string into one suitable for use in-game
 *
 * @param string The string to be converted.
 * @return The number of characters converted.
 */
size_t ascii2dw(uint8_t *string)
{
    uint8_t i, j;
    int len, alphalen;

    len = strlen((char*)string);
    alphalen = strlen(alphabet);
    for (i=0; i < len; i++) {
        for (j=0; j < alphalen; j++) {
            if (string[i] == alphabet[j]) {
                string[i] = j;
                break;
            }
        }
    }
    return i;
}

/**
 * Converts an ASCII string to uppercase
 *
 * @param string The string to convert
 */
void touppercase(uint8_t *string) {
    char *c = (char*)string;
    while (*c) {
        *c = toupper(*c);
        c++;
    }
}

/**
 * Converts an ASCII string into one suitable for use on the title screen or
 * ending screen
 *
 * @param string The string to be converted.
 * @return The number of characters converted.
 */
size_t ascii2dw_title(uint8_t *string)
{
    uint8_t i, j;
    int len, alphalen;

    touppercase(string);

    len = strlen((char*)string);
    alphalen = strlen(title_alphabet);
    for (i=0; i < len; i++) {
        for (j=0; j < alphalen; j++) {
            if (string[i] == title_alphabet[j]) {
                string[i] = j;
                break;
            } else if (j == alphalen-1) {
                string[i] = 0x5f;
            }
        }
    }
    return i;
}

/**
 * Converts an in-game string to ASCII
 *
 * @param string The string to convert
 * @param bufsize The size of the buffer to be converted
 * @return The number of characters converted (normally the same as bufsize)
 */
size_t dw2ascii(uint8_t *string, size_t bufsize)
{
    size_t i, alphalen;

    alphalen = strlen(alphabet);
    for (i=0; i < bufsize; i++) {
        if (string[i] < alphalen) {
            string[i] = alphabet[string[i]];
        } else {
            string[i] = ' ';
        }
    }
    return bufsize;
}

uint16_t set_text(dw_rom *rom, const size_t address, char *text)
{
    size_t size = strlen(text);
    uint8_t *translated = malloc(size+1);
    uint16_t patch_end;

    strcpy((char *)translated, text);
    ascii2dw(translated);
    patch_end = patch(rom, address, strlen(text), translated);
    free(translated);
    return patch_end;
}


/**
 * Searches for a string inside the rom and replaces it with the new string
 *
 * @param rom The rom struct
 * @param text An ASCII version of the string to be replaced
 * @param replacement An ASCII version of the replacement string
 * @return returns a pointer to the beginning of the string that was replaced,
 *      or NULL if the string is not found.
 */
// static uint8_t *dwr_str_replace(dw_rom *rom, const char *text,
//                                 const char *replacement)
// {
//     int len;
//     uint8_t *start, *end;
//     char dw_text[256], dw_repl[256];
// 
//     len = strlen(text);
//     if (!len)
//         return NULL;
//     end = &rom->content[ROM_SIZE - len - 0x10];
// 
//     strncpy(dw_text, text, 256);
//     strncpy(dw_repl, replacement, 256);
//     ascii2dw((unsigned char *)dw_text);
//     ascii2dw((unsigned char *)dw_repl);
// 
//     for (start = rom->content; start < end; start++) {
//         if (!memcmp(start, dw_text, len)) {
//             memcpy(start, dw_repl, len);
//             return start;
//         }
//     }
//     return NULL;
// }
// 
/**
 * Patches the game to allow the use of torches and fairy water in battle
 *
 * @param rom The rom struct
 */
static void torch_in_battle(dw_rom *rom) {

    if (!TORCH_IN_BATTLE(rom))
        return;

    printf("Making torches and fairy water more deadly...\n");
    /* patch the jump address */
    add_hook(rom, JMP, 0xe87c, TORCH_IN_BATTLE);
    set_text(rom, 0xbc6c, "\xf8 hurled a torch at the \xf4!\xfc"
            "\xf8 sprinkled fairy water on the \xf4.\xfc"
            "\xff\xff\xff\xff\xff\xff\xff");
}

static void modify_run_rate(dw_rom *rom) {
    if (!EASY_CHARLOCK(rom))
        return;

    printf("Modifying run rate for high level monsters...\n");
    if (RANDOM_ENEMY_STATS(rom)) {
        add_hook(rom, JMP, 0xeea7, MODIFY_RUN_RATE);
    } else {
        add_hook(rom, JMP, 0xee9c, MODIFY_RUN_RATE);
    }
}

/**
 * Generates a new monster attack pattern with constraints:
 *
 * No 75% DL2 fire
 * No 75% Sleep
 */
static uint8_t attack_pattern() {
    uint8_t pattern;

    pattern = (uint8_t)mt_rand(0, 255); /* random pattern */
    if ((pattern & 0x0f) == (MOVE2_FIRE2 | MOVE2_75_PERCENT)) {
        /* 75% DL2 fire, try again... */
        pattern &= 0xfc; /* clear move 2 chance */
        pattern |= (uint8_t)mt_rand(0,2); /* new move 2 chance */
    }
    if ((pattern & 0xf0) == (MOVE1_SLEEP | MOVE1_75_PERCENT)) {
        /* 75% sleep, try again... */
        pattern &= 0xcf; /* clear move 1 chance */
        pattern |= (uint8_t)(mt_rand(0,2) << 4); /* new move 1 chance */
    }
    return pattern;
}

/**
 * Randomizes enemy attack patterns (spells)
 *
 * @param rom The rom struct
 */
static void randomize_attack_patterns(dw_rom *rom)
{
    int i;
    dw_enemy *enemy;

    if (!RANDOMIZE_PATTERNS(rom))
        return;

    printf("Randomizing enemy attack patterns...\n");

    for (i=SLIME; i <= RED_DRAGON; i++) {
        enemy = rom->enemies + i;
        enemy->pattern = 0;
        if (mt_rand_bool()) {
            enemy->pattern = attack_pattern();
        }
        if (enemy->pattern & 0x33) {
            /* base max resistance on enemy index */
            enemy->s_ss_resist &= 0xf0;
            enemy->s_ss_resist |= mt_rand(0, i/4);
        } else {
            /* no spells, max out resistance */
            enemy->s_ss_resist |= 0xf;
        }
    }
}

/**
 * Randomizes the music of the game
 *
 * @param rom The rom struct
 */
static void randomize_music(dw_rom *rom)
{
    int i;

    if (!RANDOMIZE_MUSIC(rom))
        return;

    printf("Randomizing game music...\n");

    uint8_t choices[] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x3, 0x3, 0x3, 0x4, 0x4,
                         0x4, 0x5, 0x5, 0x5, 0xf, 0xf, 0xf, 0x10, 0x10, 0x10,
                         0xe, 0xe, 0xe, 0x6, 0x7, 0x8, 0x9, 0xa, 0xb, 0xc, 0xd};


    for (i=0; i < 29; i++) {
        rom->music[i] = choices[mt_rand(0, sizeof(choices)-1)];
    }
    /* Randomize town music, Dragonlord battle music, normal battle music, and cave music */
    vpatch(rom, 0xd8f7, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xe4e8, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xe4ec, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xd0a0, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xd49d, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xdf01, 1, choices[mt_rand(0, sizeof(choices)-1)]);
}

/**
 * Disables most of the game music
 *
 * @param rom The rom struct
 */
static void disable_music(dw_rom *rom)
{
    if (!DISABLE_MUSIC(rom))
        return;

    printf("Disabling game music...\n");

    memset(rom->music, 0, 29);
    vpatch(rom, 0xd8f7, 1, 0); // Disable town music after staying at inn.
    vpatch(rom, 0xe4e8, 1, 0); // Disable Dragonlord battle music
    vpatch(rom, 0xe4ec, 1, 0); // Disable normal battle music
    vpatch(rom, 0xd0a0, 1, 0); // Disable cave music after rescuing princess gwaelin.
    vpatch(rom, 0xd49d, 1, 0); // Disable castle music after saying you love the princess.
    vpatch(rom, 0xdf01, 1, 0); // Disable overworld music after using rainbow drop.
}

/**
 * Sets an overworld zone to the specified zone
 *
 * @param rom The rom struct
 * @param x The x index of the zone to set (max 7)
 * @param y The y index of the zones to set (max 7)
 * @param value The zone number to set the specified zone to
 */
static inline void set_ow_zone(dw_rom *rom, uint8_t x, uint8_t y, uint8_t value)
{
    int zone_index;

    if (x > 7 || y > 7)  /* ignore anything out of bounds. */
        return;

    zone_index = x + 8 * y;
    if (zone_index & 1) {
        rom->zone_layout[zone_index / 2] &= 0xf0;  /* second nybble */
        rom->zone_layout[zone_index / 2] |= (0xf & value);
    } else {
        rom->zone_layout[zone_index / 2] &= 0xf; /* first nybble */
        rom->zone_layout[zone_index / 2] |= (0xf0 & (value << 4));
    }
}

/**
 * Randomizes the zone layout of the overworld.
 *
 * @param rom The rom struct
 */
static void randomize_zone_layout(dw_rom *rom)
{
    int i;
    dw_warp *tantegel = &rom->map.warps_from[WARP_TANTEGEL];

    printf("Randomizing enemy zone layout...\n");

    for (i=0; i < 32; i++) {
        rom->zone_layout[i] = 0;
        rom->zone_layout[i] |= mt_rand(3, 15) << 4;
        rom->zone_layout[i] |= mt_rand(3, 15);
    }

    /* set up zones around tantegel */
    set_ow_zone(rom, tantegel->x / 15, tantegel->y / 15, 0);
    set_ow_zone(rom, (tantegel->x) / 15 - 1, tantegel->y / 15, 1);
    set_ow_zone(rom, (tantegel->x) / 15 + 1, tantegel->y / 15, 1);
    set_ow_zone(rom, tantegel->x / 15, (tantegel->y) / 15 - 1, 2);
    set_ow_zone(rom, tantegel->x / 15, (tantegel->y) / 15 + 1, 2);
}

/**
 * Randomizes the enemies present in each zone.
 *
 * @param rom The rom struct
 */
static void randomize_zones(dw_rom *rom)
{
    int i, zone;
    const dw_enemies charlock_enemies[10] = { WEREWOLF, GREEN_DRAGON, STARWYVERN,
            WIZARD, AXE_KNIGHT, BLUE_DRAGON, STONEMAN, ARMORED_KNIGHT,
            RED_DRAGON, GOLEM };

    if (!RANDOMIZE_ZONES(rom))
        return;

    printf("Randomizing monsters in enemy zones...\n");

    zone = 0;  /* tantegel zone */
    for (i=0; i < 5; i++) {
        rom->zones[zone * 5 + i] = mt_rand(SLIME, SCORPION);
    }

    for (zone=1; zone <= 2; zone++) { /* tantegel adjacent zones */
        for (i=0; i < 5; i++) {
            rom->zones[zone * 5 + i] = mt_rand(SLIME, WOLF);
        }
    }

    for (zone=3; zone <= 15; zone++) { /* overworld/hybrid zones */
        for (i=0; i < 5; i++) {
            rom->zones[zone * 5 + i] = mt_rand(SLIME, RED_DRAGON);
        }
    }

    for (zone=16; zone <= 18; zone++) { /* charlock */
        for (i=0; i < 5; i++) {
            rom->zones[zone * 5 + i] = charlock_enemies[mt_rand(0, 9)];
        }
    }
    zone = 19;  /* swamp cave */
    for (i=0; i < 5; i++) {
        rom->zones[zone * 5 + i] = mt_rand(SLIME, RED_DRAGON);
    }
}

/**
 * Determines whether a shop contains a certain item.
 *
 * @param shop_start A pointer to the beginning of the shop items.
 * @param shop_end A pointer to the end of the shop items.
 * @param item The item to search for.
 * @return A boolean indicating whether the shop has the item or not.
 */
static BOOL shop_contains(uint8_t *shop_start, uint8_t *shop_end,
    dw_shop_item item)
{
    while (shop_start < shop_end) {
        if (*shop_start == item) {
            return TRUE;
        }
        shop_start++;
    }
    return FALSE;

}

/**
 * Randomizes the items in the weapon shops.
 *
 * @param rom The rom struct
 */
static void randomize_shops(dw_rom *rom)
{
    uint8_t *shop_start, *shop_item;
    int i, j, six_item_shop;
    dw_shop_item items[] = {
            BAMBOO_POLE, CLUB, COPPER_SWORD, HAND_AXE, BROAD_SWORD, FLAME_SWORD,
            CLOTHES, LEATHER_ARMOR, CHAIN_MAIL, HALF_PLATE, FULL_PLATE,
            MAGIC_ARMOR, SMALL_SHIELD, LARGE_SHIELD, SILVER_SHIELD,
    };
    size_t item_counts[] = { 5, 5, 5, 5, 5, 5, 5 };

    if (!RANDOMIZE_SHOPS(rom))
        return;

    printf("Randomizing weapon shop inventory...\n");

    /* make one weapon shop have 6 items */
    item_counts[mt_rand(0, 6)] = 6;
    shop_item = rom->weapon_shops;

    for (i=0; i < 7; i++) {
        shop_start = shop_item;
        for (j=0; j < item_counts[i]; j++) {
            while(shop_contains(shop_start, shop_item,
                    *shop_item = items[mt_rand(0, 14)])) {}
            shop_item++;
        }
        qsort(shop_start, item_counts[i], sizeof(uint8_t), &compare);
        *(shop_item++) = SHOP_END;
    }
}

/**
 * Randomizes the player's stat growth
 *
 * @param rom The rom struct
 */
static void randomize_growth(dw_rom *rom)
{
    int i;
    dw_stats *stats;
    uint8_t str[30];
    uint8_t agi[30];
    uint8_t  mp[30];
    uint8_t  hp[30];

    if (RANDOMIZE_GROWTH(rom)) {

        printf("Randomizing stat growth...\n");

        for (i=0; i < 30; i++) {
            hp[i] =  (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_hp_fac);
            mp[i] =  (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_mp_fac);
            str[i] = (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_str_fac);
            agi[i] = (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_agi_fac);
        }

        qsort(hp,  30, sizeof(uint8_t), &compare);
        qsort(mp,  30, sizeof(uint8_t), &compare);
        qsort(str, 30, sizeof(uint8_t), &compare);
        qsort(agi, 30, sizeof(uint8_t), &compare);

        /* Give a little hp boost for swamp mode */
        for (i=0; i < 30; i++) {
            stats = &rom->stats[i];
            stats->str = str[i];
            stats->agi = agi[i];
            stats->hp =  hp[i];
            stats->mp =  mp[i];
        }
    }

    if (BIG_SWAMP(rom)) {
        printf("Boosting early HP...\n");
        rom->stats[0].hp += 10;
        for (i=1; i < 10; i++) {
            stats = &rom->stats[i];
            stats->hp = MAX(rom->stats[i-1].hp, stats->hp + 10 - i);
        }
        for (i=10; i < 30; i++) {
            stats = &rom->stats[i];
            stats->hp = MAX(rom->stats[i-1].hp, stats->hp);
        }
    }
}

/**
 * Randomizes the order in which spells are learned.
 *
 * @param rom The rom struct
 */
static void randomize_spells(dw_rom *rom)
{
    int i, j, tmp;
    dw_stats *stats;
    uint8_t spell_levels[HURTMORE+1];

    if (!RANDOMIZE_SPELLS(rom))
        return;

    printf("Randomizing spell learning...\n");

    /* choose levels for each spell */
    for (i=HEAL; i <= HURTMORE; i++) {
        spell_levels[i] = mt_rand(1, 16);
    }

    if (PERMANENT_REPEL(rom))
        spell_levels[REPEL] = 255;
    if (PERMANENT_RADIANT(rom))
        spell_levels[RADIANT] = 255;
    if (NO_HURTMORE(rom))
        spell_levels[HURTMORE] = 255;

    if (HEAL_HURT_B4_MORE(rom)) {
        if (spell_levels[HEAL] > spell_levels[HEALMORE]) {
            tmp = spell_levels[HEAL];
            spell_levels[HEAL] = spell_levels[HEALMORE];
            spell_levels[HEALMORE] = tmp;
        }
        if (spell_levels[HURT] > spell_levels[HURTMORE]) {
            tmp = spell_levels[HURT];
            spell_levels[HURT] = spell_levels[HURTMORE];
            spell_levels[HURTMORE] = tmp;
        }
    }

    for (i=0; i < 30; i++) {
        stats = &rom->stats[i];
        stats->spells = 0;
        for (j=HEAL; j <= HURTMORE; j++) {
            /* spell masks are in big endian format */
            if (spell_levels[j] <= i+1) {
                stats->spells |= 1 << (j + 8) % 16;
            }
        }
        if (stats->spells) {
            stats->mp = MAX(stats->mp, 6);
        }
    }
}

/**
 * Go directly to the Dragonlord. Do not pass Go, do not collect 200 Gold.
 *
 * @param rom The rom struct.
 */
static void short_charlock(dw_rom *rom)
{
    dw_warp tmp;
    if (!SHORT_CHARLOCK(rom))
        return;

    printf("Shortening Charlock Castle...\n");

    /* remove stairs from the throne room */
    set_dungeon_tile(rom, CHARLOCK_THRONE_ROOM, 10, 29, TOWN_TILE_BRICK);
    /* save this in case we need it. */
    tmp = rom->map.warps_to[WARP_CHARLOCK];
    /* entering charlock leads to the bottom floor */
    rom->map.warps_to[WARP_CHARLOCK] =
            rom->map.warps_to[WARP_CHARLOCK_THRONE];
    /* last dungeon stairs will lead to the top floor. This makes a loop,
     * but it gets either shuffled or overwritten anyway. */
    rom->map.warps_to[WARP_CHARLOCK_THRONE] = tmp;
    /* swap the border tiles on top & bottom floor */
    rom->map.meta[CHARLOCK_THRONE_ROOM].border = BORDER_SWAMP;
    rom->map.meta[CHARLOCK].border = BORDER_WATER;

    if (STAIR_SHUFFLE(rom)) {
        /* add stairs to the top floor */
        set_dungeon_tile(rom, CHARLOCK, 10, 19, TOWN_TILE_STAIRS_DOWN);
    } else {
        /* add stairs to the bottom floor to access the rest of Charlock */
        rom->map.warps_to[WARP_CHARLOCK_THRONE] =
            (dw_warp){ CHARLOCK_THRONE_ROOM, 4, 24 };
        set_dungeon_tile(rom, CHARLOCK_THRONE_ROOM, 4, 24,
                TOWN_TILE_STAIRS_UP);

    }
}

/**
 * Implements changes needed for when Charlock doesn't require the Rainbow Drop
 * to enter.
 *
 * @param rom The rom struct.
 */
static void open_charlock(dw_rom *rom)
{
    int i;

    if (!OPEN_CHARLOCK(rom))
        return;

    printf("Opening Charlock and removing quest items...\n");
    /* remove the quest items since we won't need them */
    for (i=0; i <= 31; ++i) {
        if (is_quest_item(rom->chests[i].item)) {
            rom->chests[i].item = GOLD;
        }
    }
    for (i=0; i <= 3; ++i) {
        if (is_quest_item(rom->search_table->item[i]))
                rom->search_table->item[i] = 0;
    }
}

/**
 * Takes away the first bridge in the garden of Charlock's throne room, on the
 * only way to the Dragonlord, and makes the Rainbow Drop build that one.
 * place_charlock() leaves the way into Charlock open, and check_quest_items()
 * lets quest items be anywhere in front of the missing bridge.
 *
 * The game remembers a used Rainbow Drop in bit 3 of $cf, which is saved. Its
 * own rule for the bridge outside Charlock stays, but changes nothing there.
 *
 * Must follow the functions that change the music.
 *
 * @param rom The rom struct
 */
static void throne_room_bridge(dw_rom *rom)
{
    if (!THRONE_ROOM_BRIDGE(rom))
        return;

    printf("Moving the Rainbow Drop's bridge into Charlock...\n");
    set_dungeon_tile(rom, CHARLOCK_THRONE_ROOM, 27, 12, TOWN_TILE_WATER);
    add_hook(rom, JSR, 0x2cef, THRONE_BRIDGE_TILE);
    vpatch(rom, 0x2cf2, 1, 0xea);        /* NOP */

    /* used from the last bit of land before the gap ... */
    rom->map.rainbow_drop->map = CHARLOCK_THRONE_ROOM;
    rom->map.rainbow_drop->x = 26;
    rom->map.rainbow_drop->y = 12;
    vpatch(rom, 0xdebe, 1, 0x02);        /* ... to the right, not the left */
    /* carry on with this floor's music instead of the overworld's */
    vpatch(rom, 0xdf01, 1, rom->music[CHARLOCK_THRONE_ROOM - 1]);
}

/**
 * Changes the amount of experience and gold received from each enemy. Most
 * values are taken from the SFC & GBC remakes.
 *
 * @param rom The rom struct
 */
static void update_drops(dw_rom *rom)
{
    int i;

    printf("Modifying enemy drops...\n");
    const uint16_t remake_xp[] = {
              1,   2,   3,   4,   8,  12,  16,  14,  15,  18,  20,  25,  28,
             31,  40,  42, 255,  47,  52,  58,  58,  64,  70,  72, 350,   6,
             78,  83,  90,  95, 135, 105, 120, 130, 180, 155, 172, 350, 0, 0
    };
    const uint16_t remake_gold[] = {
              2,   4,   6,   8,  16,  20,  25,  21,  19,  30,  25,  42,  50,
             48,  60,  62,   6,  75,  80,  95, 110, 105, 110, 120,  10, 650,
            150, 135, 148, 155, 160, 169, 185, 165, 150, 148, 152, 143, 0, 0
    };

    for (i=SLIME; i <= DRAGONLORD_2; i++) {
        rom->enemies[i].xp =   remake_xp[i];
        rom->enemies[i].gold = remake_gold[i];
    }
}

/**
 * Changes the MP required for each spell to match the SFC & GBC remakes.
 *
 * @param rom The rom struct
 */
static void update_mp_reqs(dw_rom *rom)
{
    int i;
    const uint8_t mp_reqs[10] = {3, 2, 2, 2, 2, 6, 8, 2, 8, 5};

    printf("Changing MP requirements for spells...\n");
    for (i=0; i < 10; i++) {
        rom->mp_reqs[i] = mp_reqs[i];
    }
}

/**
 * Lowers the amount of XP required for each level, based on user specified
 * flags
 *
 * @param rom The rom struct
 */
static void lower_xp_reqs(dw_rom *rom)
{
    int i;

    if (FAST_XP(rom)) {
        printf("Changing required experience to 75%% of normal...\n");
        for (i=0; i < 30; i++) {
            rom->xp_reqs[i] = rom->xp_reqs[i] * 3 / 4;
        }
    } else if (VERY_FAST_XP(rom)) {
        printf("Changing required experience to 50%% of normal...\n");
        for (i=0; i < 30; i++) {
            rom->xp_reqs[i] = rom->xp_reqs[i] / 2;
        }
    }
}

/**
 * Changes the max hit points of each enemy. Most of these values are taken from
 * the SFC & GBC remakes.
 *
 * @param rom The rom struct
 */
static void update_enemy_hp(dw_rom *rom)
{
    int i;
    const uint8_t remake_hp[] = {
              2,   3,   5,   7,  12,  13,  13,  22,  23,  20,  16,  24,  28,
             18,  33,  39,   3,  33,  37,  35,  44,  37,  40,  40, 153,  50,
             47,  48,  38,  70,  72,  74,  65,  67,  98, 135,  99, 106, 100, 165
    };
    for (i=SLIME; i <= DRAGONLORD_2; i++) {
        rom->enemies[i].hp =   remake_hp[i];
    }
    rom->enemies[DRAGONLORD_2].hp -= mt_rand(0, 15);
}

/*
 * The randomizer's part of the title screen: 13 rows of 32 tiles under the
 * logo, from content 0x3f26 up to the attribute data at 0x3fb5 - 143 bytes.
 *
 * The game's decoder ($bd81 in bank 0) writes tiles to the screen one after
 * another: "f7 N T" is N copies of tile T, 0xfc stops once the PPU address
 * reaches $2400 and is skipped before that, and any other byte is one tile.
 * Rows are not part of the format, so the blank space between two lines of
 * text is one run however many rows it spans.
 */
#define TITLE_START  0x3f26
#define TITLE_END    0x3fb5
#define TITLE_ROWS   13
#define TITLE_WIDTH  32
#define TITLE_BLANK  0x5f
#define TITLE_RUN    0xf7
#define TITLE_SKIP   0xfc

/**
 * Centres a line of text on one row of the title screen.
 *
 * @param tiles The title screen's tiles, TITLE_ROWS rows of TITLE_WIDTH.
 * @param row The row to put the text on.
 * @param text The text. The title font has no lower case; anything it cannot
 *      draw becomes a blank, and anything past 32 characters is cut.
 */
static void title_line(uint8_t *tiles, int row, const char *text)
{
    uint8_t dw_text[TITLE_WIDTH + 1] = { 0 };
    size_t len = MIN(strlen(text), TITLE_WIDTH);

    memcpy(dw_text, text, len);
    ascii2dw_title(dw_text);
    memcpy(&tiles[row * TITLE_WIDTH + (TITLE_WIDTH - len) / 2], dw_text, len);
}

/**
 * Writes the title screen's tiles into the rom as compactly as the decoder
 * allows: any run of 4 or more of one tile as "f7 N T", the rest one byte per
 * tile, and what is left of the space filled with 0xfc, which the decoder
 * skips until the attribute data that follows has been drawn.
 *
 * @return FALSE if the tiles do not fit, which cannot happen with lines of 32
 *      characters or less (the worst case uses about 120 of the 143 bytes).
 */
static BOOL title_write(dw_rom *rom, const uint8_t *tiles)
{
    uint8_t *pos = &rom->content[TITLE_START];
    uint8_t *end = &rom->content[TITLE_END];
    size_t i = 0, run, count = TITLE_ROWS * TITLE_WIDTH;

    while (i < count) {
        for (run=1; i + run < count && run < 255
                && tiles[i + run] == tiles[i]; run++);
        if (run >= 4) {
            if (end - pos < 3)
                return FALSE;
            pos = pvpatch(pos, 3, TITLE_RUN, run, tiles[i]);
        } else {
            if (end - pos < (ptrdiff_t)run)
                return FALSE;
            pos = ppatch(pos, run, &tiles[i]);
        }
        i += run;
    }
    while (pos < end)
        *pos++ = TITLE_SKIP;
    return TRUE;
}

/**
 * Updates the title screen with the randomizer version, flags, and seed number.
 *
 * @param rom The rom struct
 */
static void update_title_screen(dw_rom *rom)
{
    uint8_t tiles[TITLE_ROWS * TITLE_WIDTH];
    char seed[21];

    printf("Updating title screen...\n");
    memset(tiles, TITLE_BLANK, sizeof(tiles));
    title_line(tiles, 1, "RANDOMIZER");
    title_line(tiles, 3, VERSION);
    /* A plain word for anyone watching: this ROM has a spoiler log, so it is
     * not the race game. An even length, so it centres exactly on the
     * 32-tile row; "SPOILER" sat half a tile left. */
    if (SPOILER_LOG(rom)) {
        title_line(tiles, 6, "SPOILERS");
        /* Colour it like RANDOMIZER. 0x3fc4 is the attribute byte for tile
         * rows 20-23 in the title data (f7 08 ff = 8 x 0xff); its high
         * nibble covers rows 22-23, where SPOILERS is. 0xff -> 0xaf moves
         * those rows from palette 3 to palette 2, the one RANDOMIZER's row
         * uses (0x3fc1, 0xa5); the version on row 20 keeps palette 3. */
        vpatch(rom, 0x3fc4, 1, 0xaf);
    }
    title_line(tiles, 8, (const char *)rom->flags_encoded);
    snprintf(seed, sizeof(seed), "%"PRIu64, rom->seed);
    title_line(tiles, 10, seed);

    if (!title_write(rom, tiles))
        printf("An unexpected error occurred while updating the title "
                "screen!\n");
}


/**
 * Patches in functionality for the fighter's ring (+2 ATK)
 *
 * @param rom The rom struct
 */
static void dwr_fighters_ring(dw_rom *rom)
{

    printf("Fixing the fighter's ring...\n");
    /* fighter's ring fix */
    vpatch(rom, 0xf0fc, 4, 0x20, 0x7d, 0xff, 0xea);
    vpatch(rom, 0xff7d, 17,
        /* ff7d: */
        0x85, 0xcd,      /* STA $00CD  ; replaces code removed from $F00C    */
        0xa5, 0xcf,      /* LDA $00CF  ; load status bits                    */
        0x29, 0x20,      /* AND #$20   ; check bit 6 (fighter's ring)        */
        0xf0, 0x06,      /* BEQ $FF8B                                        */
        0xa5, 0xcc,      /* LDA $00CC  ; load attack power                   */
        0x69, 2,         /* ADC #$02   ; add fighter's ring power.           */
        0x85, 0xcc,      /* STA $00CC  ; store new attack power              */
        /* ff8b: */
        0x4c, 0x54, 0xff /* JMP $FF54  ; jump to next section                */
    );
    vpatch(rom, 0xff54, 3,
        /* ff54: */
        0xa5, 0xcf,      /* LDA $00CF   ; replaces code removed from $F00E   */
        0x60             /* RTS                                              */
    );
}

/**
 * Patches in functionality for the death necklace (+10ATK, -25%HP)
 *
 * @param rom The rom struct
 */
static void dwr_death_necklace(dw_rom *rom)
{


    if (!DEATH_NECKLACE(rom))
        return;

    printf("Adding functionality to the death necklace...\n");

    vpatch(rom, 0xe260, 1, 0);  /* set death necklace chance to 100% */

    vpatch(rom, 0xff54, 31,
            /* ff54: */
            0x24, 0xcf,  /* AND #$80  ; check bit 8 (death necklace)       */
            0x10, 0x18,  /* BPL $FF71                                      */
            0xa5, 0xca,  /* LDA $00CA ; load max HP                        */
            0x46, 0xca,  /* LSR $00CA ; divide max HP by 4                 */
            0x46, 0xca,  /* LSR $00CA                                      */
            0x38,        /* SEC       ; Set the carry bit (no borrow)      */
            0xe5, 0xca,  /* SBC $00CA ; subtract the result                */
            0x85, 0xca,  /* STA $00CA ; rewrite max HP                     */
            0xc5, 0xc5,  /* CMP $00C5 ; compare to current HP              */
            0xb0, 0x02,  /* BCS $FF69                                      */
            0x85, 0xc5,  /* STA $00C5 ; set current HP to max HP           */
            /* ff69: */
            0x18,        /* CLC       ; Clear the carry bit                */
            0xa5, 0xcc,  /* LDA $00CC ; load attack power                  */
            0x69, 0x0a,  /* ADD #$0A  ; add 10                             */
            0x85, 0xcc,  /* STA $00CC ; rewrite attack power               */
            /* ff70: */
            0xa5, 0xcf,  /* LDA $00CF ; replaces code removed from $F00E   */
            0x60         /* RTS                                            */
        );
}

/**
 * Inserts code to handle 2 byte xp and gold values
 *
 * @param rom The rom struct
 */
static void support_2_byte_xp_gold(dw_rom *rom)
{
    int ss_lvl = 1; /* level to not scale metal slime xp */

    if (SCALED_SLIMES(rom)) {
        printf("Reducing early metal rewards...\n");
        if (rom->enemies[METAL_SLIME].xp > 255)
            rom->enemies[METAL_SLIME].xp = 255; /* make sure xp <= 255 */
        ss_lvl = 8;
    }

    /* Note that this code won't work properly if scaled slimes is on and
     * metal slimes are set to give more than 255XP. If that is changed then
     * this code will need to be reworked.
     */
    vpatch(rom, 0x0ea0f,   77,
        0xad,  0x07,  0x01,  /*     lda $0107                                */
        0x85,  0x01,         /*     sta $01                                  */
        0xa5,  0xe0,         /*     lda $e0  ;                               */
        0xc9,  0x10,         /*     cmp #16  ;                               */
        0xd0,  0x0d,         /*     bne +                                    */
        0xa5,  0xc7,         /*     lda $c7                                  */
        0xc9,  ss_lvl,       /*     cmp ss_lvl                               */
        0xb0,  0x07,         /*     bcs +                                    */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x85,  0x00,         /*     sta $00                                  */
        0x20,  0xcb,  0xc7,  /* +   jsr b3_c7cb                              */
        0xef,                /*     hex ef                                   */
        0xa5,  0x00,         /*     lda $00                                  */
        0x18,                /*     clc                                      */
        0x65,  0xba,         /*     adc $ba                                  */
        0x85,  0xba,         /*     sta $ba                                  */
        0xa5,  0x01,         /*     lda $01                                  */
        0x65,  0xbb,         /*     adc $bb                                  */
        0x85,  0xbb,         /*     sta $bb                                  */
        0x90,  0x06,         /*     bcc +                                    */
        0xa9,  0xff,         /*     lda #$ff                                 */
        0x85,  0xba,         /*     sta $ba                                  */
        0x85,  0xbb,         /*     sta $bb                                  */
        0xad,  0x08,  0x01,  /* +   lda $0108                                */
        0x85,  0x00,         /*     sta $00                                  */
        0xad,  0x09,  0x01,  /*     lda $0109                                */
        0x85,  0x01,         /*     sta $01                                  */
        0x20,  0xcb,  0xc7,  /*     jsr b3_c7cb                              */
        0xf0,                /*     hex f0                                   */
        0xa5,  0x00,         /*     lda $00                                  */
        0x18,                /*     clc                                      */
        0x65,  0xbc,         /*     adc $bc                                  */
        0x85,  0xbc,         /*     sta $bc                                  */
        0xa5,  0x01,         /*     lda $01                                  */
        0x65,  0xbd,         /*     adc $bd                                  */
        0x85,  0xbd,         /*     sta $bd                                  */
        0x90                 /*     bcc b3_ea63                              */
    );
}

/**
 * Makes metal slimes always have a chance to run from the hero
 *
 * @param rom The rom struct
 */
static void scared_metal_slimes(dw_rom *rom)
{

    if (!SCARED_SLIMES(rom)) {
        return;
    }

    printf("Terrorizing the Metal Slimes...\n");
    /* having the carry set upon returning gives the enemy a chance to run */
    add_hook(rom, JSR, 0xefba, SCARED_SLIMES);
}

/**
 * Adds a new goal to give the princess a cursed belt to finish the game
 *
 * @param rom The rom struct
 */
static void cursed_princess(dw_rom *rom)
{

    if (!CURSED_PRINCESS(rom))
        return;

    printf("The princess shall be cursed...\n");

    /* new dialogue */
    set_text(rom, 0x9f40, "Oh my, what a lovely corset.           ");
    /* Change a few jump addresses */
    add_hook(rom, JSR, 0xd3dc, STORE_PRINCESS_ITEM);
    add_hook(rom, JMP, 0xd40d, CURSED_PRINCESS_CHECK);
}

/**
 * Adds a new goal: bring the princess to the Dragonlord and join him to win
 *
 * @param rom The rom struct
 */
static void threes_company(dw_rom *rom)
{
    if (!THREES_COMPANY(rom))
        return;

    printf("Shall we join the Dragonlord?\n");

    set_text(rom, 0x9f69, "`I have some great ideas to spruce up this place."
            "\xfd\xfbI was thinking of putting in some new curtains, maybe a "
            "hot tub, a disco ball over here=/ ");
    vpatch(rom, 0x0d509,    8,
            0xea,               /* NOP       ; Don't reset the quest byte    */
            0xea,               /* NOP       ; So we know if Gwaelin is here */
            0x85,  0xe4,        /* STA $E4   ; Original Code                 */
            0x20,  0xbc,  0xc4, /* JSR $C4C0 ; Jump to three's company code  */
            0xea                /* NOP                                       */
    );
    add_hook(rom, JSR, 0xd50d, THREES_COMPANY_CHECK);
}

/**
 * Makes all caves visible without using radiant or a torch.
 *
 * @param rom The rom struct
 */
static void permanent_torch(dw_rom *rom)
{
    if (!PERMANENT_TORCH(rom))
        return;

    printf("Illuminating all the caves...\n");

    vpatch(rom, 0x2f18,    2,
            0xa9,  0x03         /* LDA #$03  ; Set light radius to 3 instead */
                                /*           ; of 1 when loading map         */
    );
    vpatch(rom, 0xca60,    2,
            0xc9, 0x03          /* CMP #$03  ; Don't decrease the light */
                                /*           ; radius if it's 3. */
    );
}

/**
 * Makes Erdrick's Cave visible without a torch, leaving every other map alone.
 *
 * Permanent Torch and Permanent Radiant are both supersets of this, so
 * either one wins when set with it. Radiant's radius-7 patch sits inside
 * the block this replaces at $2f12.
 *
 * @param rom The rom struct
 */
static void tablet_cave_torch(dw_rom *rom)
{
    if (!TABLET_CAVE_TORCH(rom) || PERMANENT_TORCH(rom) || PERMANENT_RADIANT(rom))
        return;

    printf("Lighting Erdrick's Cave...\n");

    /* Permanent Torch cannot just be narrowed to one map: it does not light
     * caves directly. The map-load block sets the radius only for maps < 15,
     * so a cave inherits whatever the overworld left. Replace the whole block
     * with a map-aware call - 13 bytes out, 3 in, 10 padded. */
    add_hook(rom, JSR, 0x2f12, TABLET_TORCH_RADIUS);
    nop(rom, 0x2f15, 10);

    /* The radius decays unless this compare says otherwise. Radiant grows the
     * radius to 7 and then fades it by 2 at a time, passing through 3 on the
     * way down, so leaving this half ungated would quietly stop it at 3 and
     * make Radiant permanent everywhere - 4 bytes out, 3 in, 1 padded. */
    add_hook(rom, JSR, 0xca5e, TABLET_TORCH_HOLD);
    nop(rom, 0xca61, 1);

    /* Tablet Cave takes its own light back when the player leaves, but the
     * Torch item produces identical state. Using it hands the light to the
     * player so it survives the way a vanilla torch does - 4 bytes out, 3 in,
     * 1 padded. */
    add_hook(rom, JSR, 0xdd34, TABLET_TORCH_USED);
    nop(rom, 0xdd37, 1);
}

/**
 * Makes all caves as bright as Radiant, permanently.
 *
 * Radiant is the same mechanism Permanent Torch patches, at a larger radius:
 * the spell grows the light radius to 7 and starts a timer, and each time the
 * timer runs out the radius drops by 2 unless the compare at $ca60 says
 * otherwise. So this is Permanent Torch's two patches at 7 instead of 3.
 *
 * Must run after permanent_torch(): it rewrites the same two bytes, which is
 * what makes it take precedence when both flags are set. Radiant itself is
 * dropped from spell learning in randomize_spells(), the same way Permanent
 * Repel drops Repel.
 *
 * @param rom The rom struct
 */
static void permanent_radiant(dw_rom *rom)
{
    if (!PERMANENT_RADIANT(rom))
        return;

    printf("Making Radiant permanent...\n");

    vpatch(rom, 0x2f18,    2,
            0xa9,  0x07         /* LDA #$07  ; Set light radius to 7 instead */
                                /*           ; of 1 when loading map         */
    );
    vpatch(rom, 0xca60,    2,
            0xc9, 0x07          /* CMP #$07  ; Don't decrease the light */
                                /*           ; radius if it's 7. */
    );
    /* The Torch item sets radius 3 with the timer stopped, so left alone it
     * would dim a Radiant-lit cave for the rest of the dungeon. */
    vpatch(rom, 0xdd47,    2,
            0xa9, 0x07          /* LDA #$07  ; A torch keeps the light at 7 */
    );
}

/**
 * Discounts all weapon and armor prices..
 *
 * @param rom The rom struct
 */
static void summer_sale(dw_rom *rom)
{
    size_t i;
    double discount;

    if (!SUMMER_SALE(rom))
        return;

    for (i=0; i < 17; i++) {
        /* if it's a maybe flag, only apply about half the time */
        if (SUMMER_SALE(rom) & 0xAA && mt_rand_bool())
            continue;
        discount = mt_rand_double_ranged(0.35, 0.65);
        rom->weapon_price_display[i] = rom->weapon_prices[i] =
            (uint16_t)(rom->weapon_prices[i] * discount);
    }
}

/**
 * Progressive Equipment with Random Weapon Prices: sorts each chain's prices so
 * every tier costs no more than the one above it. Random prices are drawn per
 * item over the whole range, so without this the Bamboo Pole, Clothes or Small
 * Shield - each gating its whole chain - costs over 1,500 gold in about two
 * seeds of three. The same random prices are kept, only handed out
 * cheapest-first, and no RNG is used. Runs after Summer Sale, whose per-item
 * discount could re-order them. Erdrick's Sword and Armor are not sold and
 * keep their prices.
 *
 * Original prices are already in order and Summer Sale alone cannot reorder
 * them (its discounts differ by at most 1.86x, every step up a chain is at
 * least 2.5x), so this only matters with Random Weapon Prices.
 *
 * @param rom The rom struct
 */
static void progressive_prices(dw_rom *rom)
{
    /* first and last index of each chain in the 17-entry price table */
    const size_t chains[3][2] = { {0, 5}, {7, 12}, {14, 16} };
    size_t c, i, j;
    uint16_t price, display;

    if (!PROGRESSIVE_EQUIPMENT(rom) || !RANDOM_PRICES(rom))
        return;

    printf("Sorting equipment prices by tier...\n");
    for (c=0; c < 3; c++) {
        /* insertion sort; display prices move with their prices */
        for (i=chains[c][0] + 1; i <= chains[c][1]; i++) {
            price = rom->weapon_prices[i];
            display = rom->weapon_price_display[i];
            for (j=i; j > chains[c][0] && rom->weapon_prices[j-1] > price; j--) {
                rom->weapon_prices[j] = rom->weapon_prices[j-1];
                rom->weapon_price_display[j] = rom->weapon_price_display[j-1];
            }
            rom->weapon_prices[j] = price;
            rom->weapon_price_display[j] = display;
        }
    }
}

/**
 * Modifies the status window to show a death counter
 *
 * @param rom The rom struct
 */
static void death_counter(dw_rom *rom)
{

    if (!DEATH_COUNTER(rom))
        return;

    /* hook the stats display code */
    add_hook(rom, JSR, 0x6378, DISPLAY_DEATHS);

    /* patch the status window pointer */
    vpatch(rom, 0x06f6e,    1,  0xcb);

    /* patch the pop-up stats window and status window */
    vpatch(rom, 0x06fb1,    1,  0x07);
    vpatch(rom, 0x06fc7,   12,
            0x27,  0x99,  0xff,  0xff,  0x21,  0x0b,  0x14,  0x35,  0x88,
            0x85,  0xb1,  0x85);
}

/**
 * Modifies the level up routine to display the spells learned rather than 
 * just indicating that you have learned a spell
 *
 * @param rom The rom struct
 */
static void show_spells_learned(dw_rom *rom)
{
    /* patch the level up text */
    vpatch(rom, 0x0ae97,    1,  0xfb); /* replace CR with wait arrow */
    set_text(rom, 0xaeab, "the spell \xf6"); /* F6 = spell name */

    vpatch(rom, 0x03fe0,   14,
                                /* save_spells:                              */
            0xa5,  0xce,        /*   lda $ce     ; load current spells (lo)  */
            0x85,  0xdc,        /*   sta $dc     ; store at $dc              */
            0xa5,  0xcf,        /*   lda $cf     ; load current spells (hi)  */
            0x85,  0xdd,        /*   sta $dd     ; store at $dd              */
            0x4c,  0x50,  0xf0, /*   jmp b3_f050 ; update to new level stats */
            0xff,  0xff,  0xff);
    vpatch(rom, 0x0ea76,    3,
            0x20, 0xe0,  0xbf   /*   jsr save_spells                         */
            );
    vpatch(rom, 0x0eae6,   46,
            0xa0,  0x10,        /*   ldy #$10    ; Start at 16               */
            0xa5,  0xdc,        /*   lda $dc     ; load old spells known     */
            0x45,  0xce,        /*   eor $ce     ; xor with new spells known */
            0x48,               /* - pha         ; push on the stack         */
            0x29,  0x01,        /*   and #1      ; is the current spell new? */
            0xf0, 0x0b,         /*   beq +       ; no, go to next spell      */
            0x98,               /*   tya         ; transfer the index to A   */
            0x48,               /*   pha         ; push to the stack         */
            0x20,  0xf0,  0xdb, /*   jsr b3_dbf0 ; prepare spell name        */
            0x20,  0xcb,  0xc7, /*   jsr b3_c7cb ; print new spell text      */
            0xf2,               /*   hex f2                                  */
            0x68,               /*   pla         ; pull the Y value          */
            0xa8,               /*   tay         ; transfer to Y             */
            0x68,               /* + pla         ; pull stored new spells    */
            0x4a,               /*   lsr         ; shift right               */
            0xc8,               /*   iny         ; increment spell index     */
            0xc0,  0x1a,        /*   cpy #$1a    ; if Y is 26, we're done    */
            0xf0,  0x11,        /*   beq +                                   */
            0xc0,  0x18,        /*   cpy #$18    ; if Y is 18,               */
            0xd0,  0xe5,        /*   bne -       ;                           */
            0xa5,  0xdd,        /*   lda $dd     ; load second spell byte    */
            0x45,  0xcf,        /*   eor $cf     ; xor with new spells       */
            0x29,  0x03,        /*   and #$3     ; we only need 2 bits here  */
            0xd0,  0xdd,        /*   bne -       ; if it's not empty,        */
            0xea,               /*   nop         ;    continue               */
            0xea,               /*   nop                                     */
            0xea,               /*   nop                                     */
            0xea,               /*   nop                                     */
            0xea                /*   nop                                     */
                                /*   +                                       */
        );
}

/**
 * Other various patches for gameplay, such as silver harp enemies, town and
 * dungeon map changes and moving some NPCs.
 *
 * @param rom The rom struct
 */
static void other_patches(dw_rom *rom)
{
    printf("Applying various patches...\n");

    /* Replace "Thou cannot enter here.". If a player finds this, it's a bug */
    set_text(rom, 0x8256, "Thou hast found a bug/ ");

    /* convert PRG1 to PRG0 */
    vpatch(rom, 0x03f9e, 2,  0x37,  0x32);
    vpatch(rom, 0x0af6c, 1,  0xef);

    /* open the fairy water shop in breconnary */
    vpatch(rom, 0x0074e, 1,  0x6f);
    vpatch(rom, 0x0076c, 1,  0x6f);
    vpatch(rom, 0x0077a, 1,  0x46);

    /* make search actually open a chest */
    vpatch(rom, 0xe1dc, 2, 0xfd, 0xe1);

    /* Have the jerk take the token along with staff & stones */
    vpatch(rom, 0x0d383,    2,  0xd5,  0xbf); /* jump to new code below */
    vpatch(rom, 0x03fd5,    8,
            0x20,  0x4b,  0xe0, /* JSR $E04B ; replace the rewritten code    */
            0xa9,  0x07,        /* LDA #$07  ; remove token from inventory   */
            0x4c,  0x4b,  0xe0  /* JMP $E04B ; jump to remove code           */
    );

    vpatch(rom, 0xde23, 10, /* Changes the enemies summoned by the harp.     */
        0x29, 0x7,          /* AND #$07    ; limit the random number to 0-7  */
        0xaa,               /* TAX         ; move value to the X register    */
        0xbd, 0x54, 0xf5,   /* LDA #F554,X ; load a monster from zone 1-2    */
        0xea,               /* NOP         ; fill in the rest with NOP       */
        0xea,               /* NOP                                           */
        0xea,               /* NOP                                           */
        0xea                /* NOP                                           */
    );
    vpatch(rom, 0x42a, 1, 0x47);  /* add new stairs to the throne room */
    vpatch(rom, 0x2a9, 1, 0x45);  /* add new stairs to the 1st floor */
    vpatch(rom, 0x2c7, 1, 0x66);  /* add a new exit to the first floor */
    /* replace the charlock loop stairs with some for tantegel */
    vpatch(rom, 0xf437, 3, 5, 1, 8);
    vpatch(rom, 0xf4d0, 3, 4, 1, 7);
    set_dungeon_tile(rom, CHARLOCK_CAVE_6, 9, 0, DUNGEON_TILE_BRICK);
    /* Sets the encounter rate of Zone 0 to be the same as other zones. */
    vpatch(rom, 0xcebf, 3, 0x4c, 0x04, 0xcf);  /* skip over the zone 0 code */
    vpatch(rom, 0xe74d, 1, 9);  /* buff the hurt spell */
    vpatch(rom, 0xdbc1, 1, 18);  /* buff the heal spell */
    /*
     * Cursed heroes are turned away at the castle gate, and the King throws
     * one out who died, but nothing checks for a curse when a saved game is
     * continued. Use the King's own code for that too.
     */
    vpatch(rom, 0xca1b, 2, 0xc9, 0xc6);  /* JSR $c6c9 instead of $cb47 */
    vpatch(rom, 0xc6c9, 18,
        0x20, 0x47, 0xcb,  /* JSR $cb47  ; start in the throne room        */
        0xa5, 0xcf,        /* LDA $cf                                      */
        0x29, 0xc0,        /* AND #$c0   ; death necklace or cursed belt   */
        0xf0, 0x08,        /* BEQ $c6da                                    */
        0x68,              /* PLA        ; not back to the King's greeting */
        0x68,              /* PLA                                          */
        0x20, 0xe7, 0xed,  /* JSR $ede7  ; "Leave at once", and out        */
        0x4c, 0x9b, 0xca,  /* JMP $ca9b  ; the main loop                   */
        0x60               /* RTS                                          */
    );

    /* fixing some annoying roaming npcs */
    vpatch(rom, 0x18ee, 1, 0xa7); /* move the stupid old man from the item shop */
    vpatch(rom, 0x90f,  1, 0x6f); /* quit ignoring the customers */
    vpatch(rom, 0x93c,  1, 0x6f); /* quit ignoring the customers */
    vpatch(rom, 0x17a2, 3, 0, 0, 0); /* delete roaming throne room guard */
    vpatch(rom, 0xf131, 2, 0x69, 0x03); /* Lock the stat build modifier at 3 */

    /* I always hated this wording */
    set_text(rom, 0xad85,  "The spell had no effect");
    /* Disable the continue thy quest? dialogue */
    nop(rom, 0xD446, 0x19);
}

/**
 * This is a temporary place for the new dw4 style running code
 *
 * This makes sure the player succeeds in running after x attempts
 */
static void new_run_code(dw_rom *rom)
{

    if (!ALTERNATE_RUNNING(rom))
        return;

    printf("Enabling alternate running algorithm...\n");

    add_hook(rom, JSR, 0xe4ed, 0xe142);
    vpatch(rom, 0xe50b, 3,
        JSR, 0x42, 0xe1   /*    jsr $e14b  ; battle start                   */
    );
    /* Just sticking this code in some cleared up space for now */
    /* Loads 3 to the run attempt countdown */
    vpatch(rom, 0xe142, 9,
        0xa9, 0x03,       /*   ; lda #$03                                   */
        0x8d, 0x08, 0x71, /*   ; sta $7108                                  */
        0x00, 0x0c, 0x17, /*   ; replace the break call that was removed    */
        0x60              /*   ; rts                                        */
    );
    vpatch(rom, 0xee91, 3,
        JSR, 0x4b, 0xe1   /*    jsr $e14b  ; jump to 4th run attempt chk  */
    );

    /* $7108 is a random byte that shouldn't be in use.
     * TODO: move it somewhere better later. */
    vpatch(rom, 0xe14b, 15,
        0xad, 0x08, 0x71, /*    lda $7108                                  */
        0xd0, 0x04,       /*    bne +                                      */
        0x38,             /*    sec        ; 4th attmept, yatta!           */
        0x68, 0x68,       /*    pla x2, pull return address from the stack */
        0x60,             /*    rts                                        */
        0xce, 0x08, 0x71, /*  + dec $7108                                  */
        JMP , 0x5b, 0xc5  /*    jmp $C55B  ; call rng and proceed          */
    );
}

/**
 * Enables top to bottom wrapping of the menu cursor.
 *
 * @param rom The rom struct.
 */
static void dwr_menu_wrap(dw_rom *rom)
{
    if (!MENU_WRAP(rom))
        return;

    printf("Enabling menu cursor wrap-around...\n");

    /* implement up/down wraparound for most menus (from @gameboy9) */
    vpatch(rom, 0x69e0, 4,
        /* 69e0 */
        0x4c, 0xa0, 0xbe,  /* JMP $BEA0 */
        0xea               /* NOP */
    );
    vpatch(rom, 0x6a23, 4,
        /* 6a23: */
        0x4c, 0xcd, 0xbe,  /* JMP #BECD */
        0xea               /* NOP */
    );
    vpatch(rom, 0x7ea0, 45,
        /* 7e9e: */
        0xa5, 0x45,        /* LDA $0045 ; Load the map number */
        /* 7ea0: */
        0xf0, 0x57,        /* BEQ $7EFB ; if it's 0 (the title screen), jump to $7EFB */
        0xad, 0xe5, 0x64,  /* LDA $64E5 ; load ??? */
        0xc9, 0x04,        /* CMP #$04  ; compare to ??? */
        0xf0, 0x1e,        /* BEQ $7ED7 ; if equal branch to $7ED7 (return) */
        0x20, 0x30, 0xab,  /* JMP $AB30 ; jump to $AB30 */
        0xa5, 0xd9,        /* LDA $00D9 ; load cursor y position */
        0xd0, 0x14,        /* BNE $7ED4 ; if it's not 0, jump to $7ED4 */
        /* 7eb0: */
        0xad, 0xe5, 0x64,  /* LDA $64E5 ; load ? */
        0xe9, 0x03,        /* SBC #$03  ; subtract 3 */
        0x4a,              /* LSR       ; divide by 2 */
        0xe9, 0x00,        /* SBC #$00  ; subtract 0 (?) */
        0x85, 0xd9,        /* STA $00D9 ; rewrite map number (?) */
        0x0a,              /* ASL       ; multiply by 2 (?) */
        0x6d, 0xf3, 0x64,  /* ADC $64F3 ; add ??? */
        0x8d, 0xf3, 0x64,  /* STA $64F3 ; write to ??? */
        /* 7ec2: */
        0x4c, 0x27, 0xaa,  /* JMP $AA27 ; jump to $AA27 */
        /* 7ed4: */
        0x4c, 0xe4, 0xa9,  /* JMP $A9E4 ; jump to $A9E4 */
        /* 7ed7: */
        0x60,              /* RTS       ; return */
        0xa5, 0xd9,        /* LDA $00D9 ; load cursor y position */
        0x60               /* RTS       ; return */
    );
    vpatch(rom, 0x7ecd, 46,
        /* 7ecb: */
        0x48,              /* PHA       ; push A to stack */
        0xa5, 0x45,        /* LDA $0045 ; Load map number */
        0xf0, 0x30,        /* BEQ $7F00 ; if it's 0, branch to $7F00 */
        /* 7ed0: */
        0xad, 0xe5, 0x64,  /* LDA $64E5 ; load ??? */
        0xc9, 0x04,        /* CMP #$04  ; compare to 4 */
        0xf0, 0x20,        /* BEQ $7EFB ; if it's 4, branch to $7EFB */
        0x20, 0x30, 0xab,  /* JSR $AB30 ; jump to $AB30 */
        0x68,              /* PLA       ; pull A from stack */
        0xc5, 0xd9,        /* CMP $00D9 ; compare to map number */
        0xd0, 0x15,        /* BNE $7EF4 ; if they are equal, branch to $7EF4 */
        0xa9, 0x01,        /* LDA #$01  ; set A to 1 */
        /* 7ee1: */
        0x85, 0xd9,        /* STA $00D9 ; set map number to 1 */
        0xad, 0xf3, 0x64,  /* LDA $64F3 ; load ??? */
        0x29, 0x01,        /* AND #$01  ; limit to only the lowest bit */
        0xd0, 0x02,        /* BNE $7EEC ; if it's odd, branch to $7EEC */
        0x69, 0x02,        /* ADC #$02  ; add 2 */
        /* 7eec: */
        0x69, 0x01,        /* ADC #$01  ; add 1 */
        /* 7eee: */
        0x8d, 0xf3, 0x64,  /* STA $64F3 ; store at $64F3 */
        0x4c, 0xe4, 0xa9,  /* JMP $A9E4 ; jump to $A9E4 */
        /* 7ef4: */
        0x4c, 0x27, 0xaa,  /* JMP $AA27 ; jump to $AA27 */
        /* 7ef7: */
        0x68,              /* PLA       ; pull A from stack */
        /* 7ef8: */
        0x60               /* RTS       ; return */
    );
    vpatch(rom, 0x7efb, 7,
        /* 7efb: */
        0xa5, 0xd9,        /* LDA $00D9 ; load map number */
        0xf0, 0xfb,        /* BEQ $7EF8 ; if it's 0, branch to $7EF8 (return) */
        0x4c, 0xe4, 0xa9   /* JMP $A9E4 ; jump to $A9E4 */
    );
    vpatch(rom, 0x7f02, 8,
        /* 7f02: */
        0x68,              /* PLA       ; pull A from stack */
        0xc5, 0xd9,        /* CMP $00D9 ; compare to map number */
        0xf0, 0xf3,        /* BEQ $7EF8 ; if equal, jump to $7EF8 (return) */
        0x4c, 0x27, 0xaa   /* JMP $A9E4 ; jump to $A9E4 */
    );
}

/**
 * Rewrites the forced encounter routines to read from a table rather than 
 * being hard-coded. This clears enough space to allow for 8 "spikes" rather
 * than the normal 3.
 *
 * @param rom The rom struct.
 */
static void spike_rewrite(dw_rom *rom)
{
    size_t i=0;
    const dw_enemies spike_enemies[] = {
        GREEN_DRAGON, AXE_KNIGHT, BLUE_DRAGON, STONEMAN, ARMORED_KNIGHT,
        RED_DRAGON, GOLEM };
    const size_t spike_enemy_count = sizeof(spike_enemies)/sizeof(dw_enemies);
    uint8_t spikes[] = {
        AXE_KNIGHT, GREEN_DRAGON, GOLEM, SLIME, SLIME, SLIME, SLIME, SLIME };

    if (RANDOMIZE_ZONES(rom)) {
        for (i=0; i < 3; i++) {
            spikes[i] = spike_enemies[mt_rand(0, spike_enemy_count-1)];
        }
    }

    /* patch some jump addresses */
    vpatch(rom, 0x03263,    2,  0xca,  0xbf);
    vpatch(rom, 0x0335d,    2,  0xca,  0xbf);
    vpatch(rom, 0x033e9,    2,  0xca,  0xbf);
    vpatch(rom, 0x03515,    2,  0xca,  0xbf);

    /* save the previous tile you were on */
    vpatch(rom, 0x03fca,   11,
            0xa5,  0x3a,       /*   lda X_POS                                */
            0x85,  0xdc,       /*   sta _UNUSED_DC                           */
            0xa5,  0x3b,       /*   lda Y_POS                                */
            0x85,  0xdd,       /*   sta _UNUSED_DD                           */
            0x4c,  0xcc,  0xb1 /*   jmp $b1cc                                */
    );

    /* spike encounter table */
    vpatch(rom, 0x0cd7a, 40,
        /* MAP */
        HAUKSNESS, SWAMP_CAVE, CHARLOCK_THRONE_ROOM, NO_MAP, NO_MAP, NO_MAP, NO_MAP, NO_MAP,
        /* X */
               18,          4,                   25,      0,      0,      0,      0,      0,
        /* Y */
               12,         14,                   22,      0,      0,      0,      0,      0,
        /* FLAGS */
             0x00,       0x00,                 0x00,   0x80,   0x40,   0x20,   0x10,   0x08,
        /* MONSTER */
        spikes[0], spikes[1], spikes[2], spikes[3], spikes[4], spikes[5], spikes[6], spikes[7]
    );

    /* start of a spike encounter */
    vpatch(rom, 0x0cd51, 41,
            0xa2, 0x07,       /*   ldx #7                                  */
            0xa5, 0x45,       /* - lda MAP_INDEX                           */
            0xdd, 0x7a, 0xcd, /*   cmp spike_map,x                         */
            0xd0, 0x1b,       /*   bne +                                   */
            0xa5, 0x3a,       /*   lda X_POS                               */
            0xdd, 0x82, 0xcd, /*   cmp spike_x,x                           */
            0xd0, 0x14,       /*   bne +                                   */
            0xa5, 0x3b,       /*   lda Y_POS                               */
            0xdd, 0x8a, 0xcd, /*   cmp spike_y,x                           */
            0xd0, 0x0d,       /*   bne +                                   */
            0xbd, 0x92, 0xcd, /*   lda spike_flags,x                       */
            0x25, 0xe4,       /*   and QUEST_PROGRESS                      */
            0xd0, 0x33,       /*   bne +done                               */
            0xbd, 0x9a, 0xcd, /*   lda spike_monster,x                     */
            0x4c, 0xdf, 0xe4, /*   jmp start_combat                        */
            0xca,             /* + dex                                     */
            0x10, 0xdb,       /*   bpl -                                   */
            0x30, 0x28        /*   bmi +done                               */
      );

    /* ran away from a spike encounter */
    vpatch(rom, 0x0e8d4, 108,
            0xa2, 0x07,       /*    ldx #7                                   */
            0xa5, 0x45,       /* -- lda MAP_INDEX                            */
            0xdd, 0x7a, 0xcd, /*    cmp spike_map,x                          */
            0xd0, 0x43,       /*    bne +                                    */
            0xa5, 0x3a,       /*    lda X_POS                                */
            0xdd, 0x82, 0xcd, /*    cmp spike_x,x                            */
            0xd0, 0x3c,       /*    bne +                                    */
            0xa5, 0x3b,       /*    lda Y_POS                                */
            0xdd, 0x8a, 0xcd, /*    cmp spike_y,x                            */
            0xd0, 0x35,       /*    bne +                                    */
            0xbd, 0x92, 0xcd, /*    lda spike_flags,x                        */
            0x25, 0xe4,       /*    and QUEST_PROGRESS                       */
            0xd0, 0x4e,       /*    bne +done                                */
            0x20, 0xbb, 0xc6, /*    jsr b3_c6bb                              */
            0xa5, 0xdc,       /*    lda _UNUSED_DC                           */
            0x85, 0x3a,       /*    sta X_POS                                */
            0x85, 0x8e,       /*    sta X_POS_2                              */
            0x85, 0x90,       /*    sta $90                                  */
            0xa5, 0xdd,       /*    lda _UNUSED_DD                           */
            0x85, 0x3b,       /*    sta Y_POS                                */
            0x85, 0x8f,       /*    sta Y_POS_2                              */
            0x85, 0x92,       /*    sta $92                                  */
            0xa9, 0x00,       /*    lda #$00      ; No idea what this does   */
            0x85, 0x91,       /*    sta $91       ; but things can break     */
            0x85, 0x93,       /*    sta $93       ; without it. I got it     */
            0xa2, 0x04,       /*    ldx #$04      ; from the return spell    */
            0x06, 0x90,       /* -  asl $90       ; routine.                 */
            0x26, 0x91,       /*    rol $91       ;                          */
            0x06, 0x92,       /*    asl $92       ;                          */
            0x26, 0x93,       /*    rol $93       ;                          */
            0xca,             /*    dex           ;                          */
            0xd0, 0xf5,       /*    bne -         ;                          */
            0xa9, 0x02,       /*    lda #$02      ;                          */
            0x8d, 0x2f, 0x60, /*    sta $602f     ;                          */
            0x4c, 0x97, 0xb0, /*    jmp $b097                                */
            0xca,             /* +  dex                                      */
            0x10, 0xb3,       /*    bpl --                                   */
            0x30, 0x1b,       /*    bmi +done                                */

            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff, 0xff);

    /* defeated a spike encounter */
    vpatch(rom, 0x0e96b, 36,
            0xa2, 0x07,       /*   ldx #7                                    */
            0xa5, 0x45,       /* - lda MAP_INDEX                             */
            0xdd, 0x7a, 0xcd, /*   cmp spike_map,x                           */
            0xd0, 0x15,       /*   bne +                                     */
            0xa5, 0x3a,       /*   lda X_POS                                 */
            0xdd, 0x82, 0xcd, /*   cmp spike_x,x                             */
            0xd0, 0x0e,       /*   bne +                                     */
            0xa5, 0x3b,       /*   lda Y_POS                                 */
            0xdd, 0x8a, 0xcd, /*   cmp spike_y,x                             */
            0xd0, 0x07,       /*   bne +                                     */
            0xbd, 0x92, 0xcd, /*   lda spike_flags,x                         */
            0x05, 0xe4,       /*   ora QUEST_PROGRESS                        */
            0x85, 0xe4,       /*   sta QUEST_PROGRESS                        */
            0xca,             /* + dex                                       */
            0x10, 0xe1,       /*   bpl -                                     */
            0xea,             /*   nop                                       */
            0xea,             /*   nop                                       */
            0xea              /*   nop                                       */
        );
}

/* must match A7_GUARDS in expansion/bank_0.asm */
#define A7_GUARDS_MAX 32

/* Oops All Treasure Guards' guard table: four arrays of A7_GUARDS_MAX - map,
 * x, y, enemy - at $bf00 in expansion bank 3, which is expansion offset 0x3f00.
 * Must match the .org above a7_guard_map in expansion/exp_bank_3.asm. */
#define A7_GUARD_MAP     (0xbf00 - 0x8000)
#define A7_GUARD_X       (A7_GUARD_MAP + A7_GUARDS_MAX)
#define A7_GUARD_Y       (A7_GUARD_X + A7_GUARDS_MAX)
#define A7_GUARD_MONSTER (A7_GUARD_Y + A7_GUARDS_MAX)

/**
 * Determines if an item should be guarded when "treasure guards" is on
 *
 * @param item The item in question
 */
static BOOL should_be_guarded(dw_chest_content item)
{
    switch(item)
    {
        case STONES:
        case HARP:
        case TOKEN:
        case SWORD:
        case ARMOR:
            return TRUE;
        default:
            return FALSE;
    }
}

/**
 * Progressive Equipment: makes sure every weapon, armor and shield is sold in
 * at least one weapon shop. randomize_shops() draws its 36 slots from the 15
 * pieces with replacement, so pieces can go missing; each missing piece takes
 * over a random slot whose piece is sold in more than one place. With shops
 * not randomized, the vanilla shops already sell every piece and nothing
 * changes.
 *
 * @param rom The rom struct
 */
static void progressive_shops(dw_rom *rom)
{
    uint8_t *slot, *shop_start, *candidates[36], *pick;
    size_t count[SHOP_END] = { 0 }, n;
    int shop, missing;

    /* count every piece across the 7 weapon shops */
    for (slot = rom->weapon_shops, shop = 0; shop < 7; slot++) {
        if (*slot == SHOP_END)
            shop++;
        else
            count[*slot]++;
    }

    for (missing = BAMBOO_POLE; missing <= SILVER_SHIELD; missing++) {
        if (missing == ERDRICKS_SWORD || missing == ERDRICKS_ARMOR
                || count[missing])
            continue;

        /* any slot holding a duplicated piece will do: no shop sells the
         * missing piece, so it cannot end up twice in one shop */
        n = 0;
        for (slot = rom->weapon_shops, shop = 0; shop < 7; slot++) {
            if (*slot == SHOP_END)
                shop++;
            else if (count[*slot] > 1)
                candidates[n++] = slot;
        }
        /* cannot happen: 36 slots and at most 14 different pieces */
        if (!n) {
            printf("Warning: no shop slot free for a missing piece\n");
            return;
        }
        pick = candidates[mt_rand(0, n - 1)];
        count[*pick]--;
        count[missing]++;
        *pick = missing;

        /* keep the shop sorted, as randomize_shops() leaves it */
        for (shop_start = pick; shop_start > rom->weapon_shops
                && shop_start[-1] != SHOP_END; shop_start--) {}
        for (slot = pick; *slot != SHOP_END; slot++) {}
        qsort(shop_start, slot - shop_start, sizeof(uint8_t), &compare);
    }
}

/**
 * Progressive Equipment: a weapon, armor or shield can only be bought while
 * wearing the tier below it (or better), and Erdrick's Sword and Armor can
 * only be taken while wearing the Flame Sword / Magic Armor (or the item
 * itself, which is the game's usual "already have it" case). The tier logic is
 * in exp_bank_3.asm and the glue in bank_3_patch.asm ($c960).
 *
 * @param rom The rom struct
 */
static void progressive_equipment(dw_rom *rom)
{
    /* F7 = the name of the tier below the refused item (set by a8_refusal),
     * FC = end of message */
    uint8_t text[] = "Thou must first equip the \xf7.\xfc";
    uint8_t *tablet = &rom->content[0xb34c];
    size_t len = sizeof(text) - 1;

    if (!PROGRESSIVE_EQUIPMENT(rom))
        return;

    /* Message $103 must end where the tablet's text ends, and its block
     * where block 17 starts. Anything else is not the ROM this expects, so
     * leave the game alone rather than corrupt its text. */
    if (rom->content[0xb522] != 0xfc || rom->content[0xb68a] != 0xfc) {
        printf("Warning: unexpected text layout, Progressive Equipment "
                "skipped\n");
        return;
    }
    printf("Making equipment progressive...\n");
    progressive_shops(rom);
    progressive_throne_room(rom);

    /* weapon shop: check the tier before the gold ("lda $bc / sec") */
    add_hook(rom, JSR, 0xd589, A8_SHOP_GATE);

    /* Erdrick's Sword: "lda $be / and #$e0 / cmp #$e0 / bne $e2a6". $e2a3
     * stays put: five other items branch to it. */
    add_hook(rom, JSR, 0xe29b, A8_SWORD_GATE);
    vpatch(rom, 0xe29e, 5,
        0xd0, 0x06,        /* bne $e2a6 ; take it                          */
        0xea, 0xea, 0xea); /* nop x3    ; already have it -> $e2a3         */

    /* Erdrick's Armor, in the TAKE code rewrite_search_take_code() wrote:
     * "lda $be / and #$1c / cmp #$1c / beq $e345" */
    add_hook(rom, JSR, 0xe2ee, A8_ARMOR_GATE);
    vpatch(rom, 0xe2f1, 5,
        0xf0, 0x52,        /* beq $e345 ; already have it                  */
        0xea, 0xea, 0xea); /* nop x3    ; take it -> $e2f6                 */

    /* The refusal reuses message $103, the tablet's text, which nothing in
     * the randomizer can show any more (the tablet is gone). Messages are
     * found by counting terminators from the start of their 16-message
     * block, so the rest of the block ($104-$10f, up to block 17 at $b68b)
     * moves up behind the new, shorter text and the gap is filled with
     * spaces, which are never read. */
    memmove(tablet + len, &rom->content[0xb523], 0xb68b - 0xb523);
    memset(tablet + len + (0xb68b - 0xb523), 0x5f, 0xb523 - 0xb34c - len);
    ascii2dw(text);
    memcpy(tablet, text, len);
}

/**
 * Finishes every NPC's step before a Treasure Guards battle freezes them.
 *
 * A guarded chest in a town starts a battle while NPCs are walking, which the
 * game never does on its own. start_combat freezes the NPCs by setting bit 7
 * of $8d at $e576, and the end of the battle clears $8d without finishing
 * anyone's step, so an NPC caught mid-step is drawn out of place and turns
 * mid-step from then on.
 *
 * Oops All Treasure Guards has the same problem and already carries the fix:
 * a7_npc_freeze (bank_3_patch.asm) settles every NPC through
 * exp_a7_npc_settle in the expansion bank, then does the three instructions it
 * replaced. It does not depend on the guard table, so plain Treasure Guards
 * uses the same hook rather than its own copy in the fixed bank. Maps without
 * NPCs ($8d is $ff) are skipped. Installing it twice, when both options are
 * on, writes the same bytes.
 *
 * @param rom The rom struct
 */
static void settle_npcs_for_battle(dw_rom *rom)
{
    add_hook(rom, JSR, 0xe576, A7_NPC_FREEZE);
    nop(rom, 0xe579, 3);
}

/**
 * Adds "spike" tiles to chests and search locations that should be guarded
 *
 * @param rom The rom struct
 */
static void treasure_guards(dw_rom *rom)
{
    size_t i, spike_entry = 3;
    dwr_spike_table *spike = rom->spike_table;
    dw_chest *chest = rom->chests;
    dwr_search_table *search = rom->search_table;

    if (!TREASURE_GUARDS(rom))
        return;

    printf("Adding important treasure guards...\n");
    settle_npcs_for_battle(rom);

    for (i=0; i < 2; i++){
        if (should_be_guarded(search->item[i])) {
            /* if it's a maybe flag, only apply about half the time */
            if (TREASURE_GUARDS(rom) & 0xAA && mt_rand_bool())
                continue;
            spike->map[spike_entry] = search->map[i];
            spike->x[spike_entry] = search->x[i];
            spike->y[spike_entry] = search->y[i];
            do {
                spike->monster[spike_entry] = mt_rand(WYVERN, WIZARD);
            } while(spike->monster[spike_entry] == GOLEM);
            spike_entry++;
        }
    }
    for (i=0; i < CHEST_COUNT; i++){
        if (spike_entry >= 8)
            break;
        if (should_be_guarded(chest[i].item)) {
            /* if it's a maybe flag, only apply about half the time */
            if (chest[i].map == TANTEGEL_THRONE_ROOM
                || TREASURE_GUARDS(rom) == 2 && mt_rand_bool())
                continue;
            spike->map[spike_entry] = chest[i].map;
            spike->x[spike_entry] = chest[i].x;
            spike->y[spike_entry] = chest[i].y;
            do {
                spike->monster[spike_entry] = mt_rand(WYVERN, WIZARD);
            } while(spike->monster[spike_entry] == GOLEM);
            spike_entry++;
        }
    }
}

/**
 * Puts a guard on every chest, apart from the ones that must stay unguarded.
 *
 * Treasure Guards only has room for 5 guards: the forced encounter table has 8
 * slots, 3 of them vanilla, and a beaten guard is remembered in one of the 5
 * spare bits of the quest progress byte. This fills a separate table of
 * A7_GUARDS guards instead, remembers each one in its own byte of battery RAM,
 * and points the three routines that read the forced encounter table at
 * replacements that check both tables.
 *
 * Takes over from Treasure Guards when both are set: it runs afterwards and
 * clears the slots Treasure Guards filled, leaving that function untouched.
 *
 * Never guarded:
 *   - the chests in Tantegel's throne room, where the game starts
 *   - the Staff of Rain chest. The old man takes the Silver Harp before it can
 *     be opened, so dying to its guard would force the harp to be found again
 *   - any tile that already has a forced encounter
 *   - a chest or search spot that holds nothing: a guard only ever guards a
 *     treasure. An empty overworld search spot would otherwise put a fight on
 *     a tile the game no longer hints at
 *
 * @param rom The rom struct
 */
static void oops_all_treasure_guards(dw_rom *rom)
{
    size_t i, j, count = 0;
    dw_chest *chest = rom->chests;
    dwr_spike_table *spike = rom->spike_table;
    dwr_search_table *search = rom->search_table;
    uint8_t spots[CHEST_COUNT + 3][3];

    if (!OOPS_ALL_TREASURE_GUARDS(rom))
        return;

    printf("Guarding every chest...\n");

    /* take back any slots Treasure Guards filled */
    for (i=3; i < 8; i++)
        spike->map[i] = NO_MAP;

    for (i=0; i < CHEST_COUNT; i++) {
        if (chest[i].map == TANTEGEL_THRONE_ROOM || chest[i].item == STAFF
                || !chest[i].item)
            continue;
        spots[count][0] = chest[i].map;
        spots[count][1] = chest[i].x;
        spots[count][2] = chest[i].y;
        count++;
    }
    /* every search spot that holds something */
    for (i=0; i < 3; i++) {
        if (!search->item[i])
            continue;
        spots[count][0] = search->map[i];
        spots[count][1] = search->x[i];
        spots[count][2] = search->y[i];
        count++;
    }

    j = 0;
    for (i=0; i < count; i++) {
        /* a tile that is already a forced encounter keeps that encounter */
        if ((spots[i][0] == spike->map[0] && spots[i][1] == spike->x[0]
                    && spots[i][2] == spike->y[0])
                || (spots[i][0] == spike->map[1] && spots[i][1] == spike->x[1]
                    && spots[i][2] == spike->y[1])
                || (spots[i][0] == spike->map[2] && spots[i][1] == spike->x[2]
                    && spots[i][2] == spike->y[2]))
            continue;
        if (j >= A7_GUARDS_MAX) {
            printf("Warning: more guarded spots than guard slots\n");
            break;
        }
        rom->expansion[A7_GUARD_MAP + j] = spots[i][0];
        rom->expansion[A7_GUARD_X + j] = spots[i][1];
        rom->expansion[A7_GUARD_Y + j] = spots[i][2];
        do {
            rom->expansion[A7_GUARD_MONSTER + j] = mt_rand(WYVERN, WIZARD);
        } while (rom->expansion[A7_GUARD_MONSTER + j] == GOLEM);
        j++;
    }

    add_hook(rom, JMP, 0xcd51, A7_SPIKE_START);
    add_hook(rom, JMP, 0xe8d4, A7_SPIKE_RAN);
    add_hook(rom, JMP, 0xe96b, A7_SPIKE_WON);

    /* A guard can start a battle in a town, which vanilla never does, and
     * start_combat freezes the NPCs without finishing their steps, leaving
     * them out of step with the clock for good. Finish their steps at the
     * freeze itself - 6 bytes out, 3 in, 3 padded. */
    add_hook(rom, JSR, 0xe576, A7_NPC_FREEZE);
    nop(rom, 0xe579, 3);
}

/**
 * Adds hooks for sorting the player inventory when a new item is added.
 *
 * @param rom The rom struct.
 */
static void sorted_inventory(dw_rom *rom)
{
    /* patch some jump addresses */
    add_hook(rom, JSR, 0xd387, SORT_INVENTORY);
    add_hook(rom, JSR, 0xd3be, SORT_INVENTORY);
    add_hook(rom, JSR, 0xd3e8, SORT_INVENTORY);
    add_hook(rom, JSR, 0xd72b, SORT_INVENTORY);
    add_hook(rom, JSR, 0xd874, SORT_INVENTORY);
    add_hook(rom, JSR, 0xe0f4, SORT_INVENTORY);
//     add_hook(rom, JSR, 0xe13b, SORT_INVENTORY);
    add_hook(rom, JSR, 0xe279, SORT_INVENTORY);

}

/**
 * Enables various hacks to speed up gameplay, such as text and music changes.
 *
 * @param rom The rom struct.
 */
static void dwr_speed_hacks(dw_rom *rom)
{
    if (FAST_TEXT(rom)) {
        printf("Enabling fast text...\n");

        /* speed up the text */
        vpatch(rom, 0x7a33, 3, 0xea, 0xea, 0xea);

        /*
         * Searching on a chest prints "... searched the ground all about."
         * and then loads the chest table into $0320-$039b. Without the
         * per-letter frame wait, that text is still sitting in the PPU
         * buffer at $0300, so the table overwrites it: the line stops after
         * the 10th letter and the 11th becomes the first chest's map number.
         * Wait one frame so the buffer is flushed before the table loads.
         * Uses the last 6 bytes of the space freed at $e142.
         */
        vpatch(rom, 0xe1dc, 2, 0x84, 0xe1);  /* JMP $e184 instead of $e1fd */
        vpatch(rom, 0xe184, 6,
            0x20, 0x74, 0xff,  /* JSR $ff74   ; wait for NMI, flushes text */
            0x4c, 0xfd, 0xe1   /* JMP $e1fd   ; continue opening the chest */
        );
    }

    if (!SPEED_HACKS(rom))
        return;

    printf("Enabling speed hacks...\n");

    /* Following are some speed hacks from @gameboy9 */
    /* speed up encounter intros */
    vpatch(rom, 0xe40a, 3, 0xea, 0xea, 0xea);
    vpatch(rom, 0xe43d, 3, 0xea, 0xea, 0xea);
    vpatch(rom, 0xc52f, 3, 0xea, 0xea, 0xea);
    vpatch(rom, 0xef39, 1, 2);  /* speed up the player attack animation */
    vpatch(rom, 0xed35, 1, 3);  /* speed up the enemy attack animation */
    /* speed up the death music */
    vpatch(rom, 0x4d28, 1, 0x1);
    vpatch(rom, 0x4d2c, 1, 0x6);
    vpatch(rom, 0x4d3b, 1, 0x7);
    vpatch(rom, 0x4d3d, 1, 0x8);
    vpatch(rom, 0x4d3f, 1, 0x8);
    vpatch(rom, 0x4d41, 1, 0x8);
    vpatch(rom, 0x4d43, 1, 0x2);
    vpatch(rom, 0x4d45, 1, 0x2);
    vpatch(rom, 0x4d47, 1, 0x10);
    /* speed up the level up music */
    vpatch(rom, 0x462b, 1, 0xff),
    /* speed up the battle win music */
    vpatch(rom, 0x4714, 1, 1);
    vpatch(rom, 0x471a, 1, 1);
    vpatch(rom, 0x471c, 1, 1);
    vpatch(rom, 0x471e, 1, 1);
    /* speed up the fairy flute */
//     vpatch(rom, 0x4ca1, 1, 1);
//     vpatch(rom, 0x4ca3, 1, 1);
//     vpatch(rom, 0x4cb5, 1, 1);
//     vpatch(rom, 0x4cb7, 1, 1);
//     vpatch(rom, 0x4cb9, 1, 1);
//     vpatch(rom, 0x4cbd, 1, 1);
//     vpatch(rom, 0x4cd2, 1, 1);
//     vpatch(rom, 0x4cd4, 1, 1);
//     vpatch(rom, 0x4cd6, 1, 1);
//     vpatch(rom, 0x4cd8, 1, 1);
//     vpatch(rom, 0x4cda, 1, 1);
//     vpatch(rom, 0x4cdc, 1, 1);
    /* speed up the inn music */
    vpatch(rom, 0x46d4, 1, 1);
    vpatch(rom, 0x46d6, 1, 1);
    vpatch(rom, 0x46d8, 1, 1);
    vpatch(rom, 0x46da, 1, 1);
    vpatch(rom, 0x46dc, 1, 1);
    vpatch(rom, 0x46de, 1, 1);
    vpatch(rom, 0x46e0, 1, 1);
    vpatch(rom, 0x46e2, 1, 1);
    vpatch(rom, 0x46e4, 1, 1);
    vpatch(rom, 0x46e8, 1, 1);
    vpatch(rom, 0x46f1, 1, 1);
    vpatch(rom, 0x46f3, 1, 1);
    vpatch(rom, 0x46f5, 1, 1);
    vpatch(rom, 0x46f7, 1, 1);
    vpatch(rom, 0x46f9, 1, 1);
    vpatch(rom, 0x46fb, 1, 1);
    vpatch(rom, 0x46fd, 1, 1);
    vpatch(rom, 0x46ff, 1, 1);
    vpatch(rom, 0x4701, 1, 1);
    vpatch(rom, 0x4705, 1, 1);
    /* speed up spell casting */
    vpatch(rom, 0x435b, 1, 0x9e);
    vpatch(rom, 0xdb37, 1, 0x60);
//     vpatch(rom, 0xdb39, 6, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea);
//     vpatch(rom, 0xdb44, 9, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea);
}

/**
 * Removes the need for keys to open doors
 *
 * @param rom The rom struct
 */
static void no_keys(dw_rom *rom)
{
    int i;
    dw_chest *chest;

    if (!NO_KEYS(rom))
        return;

    printf("Removing the need for keys...\n");
    /* Don't require keys to open the door */
    vpatch(rom, 0xdc99, 2, 0xa9, 0x01);
    vpatch(rom, 0xdca8, 2, 0xea, 0xea);

    chest = rom->chests;
    for (i=0; i < CHEST_COUNT; i++) {
        if (chest->item == KEY)
            chest->item = GOLD;
        chest++;
    }

    /* remove the key shopkeepers */
    vpatch(rom, 0x1783, 3, 0, 0, 0);
    vpatch(rom, 0x185c, 3, 0, 0, 0);
    vpatch(rom, 0x181b, 3, 0, 0, 0);
}

/**
 * Modifications to repel:
 *   Allow repel to work in dungeons
 *   Allow permanent repel
 *
 * @param rom The rom struct
 */
static void repel_mods(dw_rom *rom)
{
    if (REPEL_IN_DUNGEONS(rom)) {
        printf("Making repel work in dungeons...\n");
        vpatch(rom, 0xcf20, 2, 0xa9, 0x01);
    }

    if (PERMANENT_REPEL(rom)) {
        printf("Making repel permanent...\n");
        vpatch(rom, 0xcf26, 2, 0xa9, 0xff);
    }
}

/**
 * Updates spell names to names used in the later games and ports.
 *
 * @param rom The rom struct
 */
static void modern_spell_names(dw_rom *rom)
{
    if (!MODERN_SPELLS(rom))
        return;

    printf("Updating to modern spell names...\n");

    set_text(rom, 0x7e56, "HEAL\xff"
                          "SIZZ\xff"
                          "SNOOZE\xff"
                          "GLOW\xff"
                          "FIZZLE\xff"
                          "EVAC\xff"
                          "ZOOM\xff"
                          "PROTECT\xff"
                          "MIDHEAL\xff"
                          "KASIZZLE\xff"
                          "\xff\xff\xff\xff\xff\xff\xff\xff");
    /* fix the repel end text */
    set_text(rom, 0x8774,  "PROTECT lost its effect.  ");
}

/**
 * Updates the Cantlin NPC dialogue to reveal the new overworld item location.
 * If there is no overworld item to search for, the NPC will just give you
 * encouragement.
 *
 * @param rom The rom struct.
 */
static void dwr_token_dialogue(dw_rom *rom)
{
    char text[73] = { 0 };
    int dx, dy, copied;

    if (!rom->search_table->item[0]) {
        set_text(rom, 0xa228, "Thou must go fight!'   ");
        set_text(rom, 0xa242, "Go forth, descendant of Erdrick, "
                "I have complete faith in thy victory!'");
    } else {
        dx = rom->search_table->x[0] - rom->map.warps_from[WARP_TANTEGEL].x;
        dy = rom->search_table->y[0] - rom->map.warps_from[WARP_TANTEGEL].y;
        if (ABS(dx) > 100 || ABS(dy) > 100) {
            snprintf((char*)text, 72, "From Tantegel Castle travel %d leagues "
                    "to the %s and %d %s/         ",
                    ABS(dy), (dy < 0) ? "north" : "south",
                    ABS(dx), (dx < 0) ? "west" : "east");
        } else {
            snprintf((char*)text, 72, "From Tantegel Castle travel %d "
                    "leagues to the %s and %d to the %s/  ",
                    ABS(dy), (dy < 0) ? "north" : "south",
                    ABS(dx), (dx < 0) ? "west" : "east");
        }
        set_text(rom, 0xa242, text);
    }
}

static inline void noir_replace(uint8_t *pal_start, uint8_t *pal_end) {
    static const uint8_t noir_lookup[] = {
        0x00, 0x2d, 0x2d, 0x2d, 0x2d, 0x2d, 0x2d, 0x2d,
        0x2d, 0x2d, 0x2d, 0x2d, 0x2d, 0x0f, 0x0f, 0x0f,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x1d, 0x0f, 0x0f,
        0x20, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
        0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x2d, 0x0f, 0x0f,
        0x30, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
        0x10, 0x10, 0x10, 0x10, 0x10, 0x3d, 0x0f, 0x0f,
    };
    for(; pal_start < pal_end; pal_start++) {
        if ((*pal_start <= 0x3f)) {
            *pal_start = noir_lookup[*pal_start];
        }
    }
}

/**
 * Covers the world in snow. This is Cyberdark86's Winter Theme, cut down to the
 * bytes that differ from the stock rom so that none of our own patches are
 * undone. It runs after the checksum is taken: a seed is the same game with it
 * on or off.
 *
 * @param rom The rom struct
 * @param sprite_name The hero sprite chosen by the user
 */
static void winter_theme(dw_rom *rom, const char *sprite_name)
{
    /* part of the original hero, facing down */
    static const uint8_t loto[] = {
        0x02, 0x04, 0x04, 0x0c, 0x04, 0x3e, 0x7f, 0x1f,
        0x23, 0x3f, 0x1f, 0x0f, 0x0f, 0x3f, 0x7f, 0x3f
    };

    if (!WINTER_THEME(rom))
        return;

    printf("Let it snow...\n");

    /* palettes */
    vpatch(rom, 0x01a48,    1,  0x21);
    vpatch(rom, 0x01a4b,    3,  0x30,  0x30,  0x10);
    vpatch(rom, 0x01a4f,    1,  0x30);
    vpatch(rom, 0x01a51,    1,  0x21);
    vpatch(rom, 0x01a58,    1,  0x21);
    vpatch(rom, 0x01a5c,    2,  0x30,  0x10);
    vpatch(rom, 0x01a5f,    1,  0x30);
    /* The window borders in caves. The original has 0x11 here, darker than on
     * every other map. */
    vpatch(rom, 0x01a68,    1,  0x21);
    vpatch(rom, 0x01a75,    1,  0x21);
    /* The armor of the original hero only. Every other sprite keeps the colors
     * it was drawn for. "Loto" can also be a custom sprite patched into the
     * input rom, so look at the graphics too. */
    if (!strcmp(sprite_name, "Loto") && rom->content[0x1a8d] == 0x12 &&
            !memcmp(&rom->content[0x12400], loto, sizeof(loto)))
        vpatch(rom, 0x01a8d,    1,  0x11);

    /* The Rainbow Drop cycles the color of the water, and then sets it to the
     * stock blue without looking at the palette. End on the snowy one, and
     * start a step later because reaching the end color is what stops it. */
    vpatch(rom, 0x0deca,    1,  0x22);
    vpatch(rom, 0x0deec,    1,  0x22);
    vpatch(rom, 0x0def8,    1,  0x21);

    /* graphics */
    vpatch(rom, 0x11610,   16,  0x60,  0x60,  0x60,  0x60,  0x60,  0x60,  0x60,
            0x60,  0x60,  0x60,  0x60,  0x60,  0x60,  0x60,  0x60,  0x60);
    vpatch(rom, 0x11620,   16,  0x00,  0xff,  0xff,  0x00,  0x00,  0x00,  0x00,
            0x00,  0x00,  0xff,  0xff,  0x00,  0x00,  0x00,  0x00,  0x00);
    vpatch(rom, 0x11630,   16,  0x00,  0xfe,  0xfe,  0x00,  0x00,  0x00,  0x00,
            0x00,  0x00,  0xfe,  0xfe,  0x00,  0x00,  0x00,  0x00,  0x00);
    vpatch(rom, 0x11640,   16,  0x00,  0x3f,  0x7f,  0x70,  0x60,  0x60,  0x60,
            0x60,  0x00,  0x3f,  0x7f,  0x70,  0x60,  0x60,  0x60,  0x60);
    vpatch(rom, 0x11650,   16,  0x60,  0x60,  0x60,  0x60,  0x70,  0x7f,  0x3f,
            0x00,  0x60,  0x60,  0x60,  0x60,  0x70,  0x7f,  0x3f,  0x00);
    vpatch(rom, 0x11660,   16,  0x06,  0x06,  0x06,  0x06,  0x06,  0x06,  0x06,
            0x06,  0x06,  0x06,  0x06,  0x06,  0x06,  0x06,  0x06,  0x06);
    vpatch(rom, 0x11670,   16,  0x00,  0xfc,  0xfe,  0x0e,  0x06,  0x06,  0x06,
            0x06,  0x00,  0xfc,  0xfe,  0x0e,  0x06,  0x06,  0x06,  0x06);
    vpatch(rom, 0x11680,   16,  0x00,  0x00,  0x00,  0x00,  0x00,  0xff,  0xff,
            0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0xff,  0xff,  0x00);
    vpatch(rom, 0x11690,   16,  0x06,  0x06,  0x06,  0x06,  0x0e,  0xfe,  0xfc,
            0x00,  0x06,  0x06,  0x06,  0x06,  0x0e,  0xfe,  0xfc,  0x00);
    vpatch(rom, 0x11a80,   16,  0xff,  0xff,  0xff,  0xff,  0xff,  0xff,  0xff,
            0xff,  0xef,  0xdf,  0xbf,  0x7f,  0xfe,  0xfd,  0xfb,  0xf7);
    vpatch(rom, 0x11f60,   16,  0xff,  0xff,  0xff,  0xff,  0xff,  0xff,  0xff,
            0xff,  0xee,  0xdd,  0xbb,  0x77,  0xee,  0xdd,  0xbb,  0x77);
}

/**
 * What? No color? This causes the PPU to stay in black and white mode.
 *
 * @param rom The rom struct.
 */
static void noir_mode(dw_rom *rom)
{
    if (!NOIR_MODE(rom))
        return;

    uint8_t *pal_start, *pal_end;

    pal_start = &rom->content[0x1a2e];
    pal_end   = &rom->content[0x1c8e];

//     noir_replace(&rom->content[0x1a2e], &rom->content[0x1c8e]);
    noir_replace(&rom->content[0x1a2e], &rom->content[0x1c83]); // omit DL
    noir_replace(&rom->content[0xbdf4], &rom->content[0xbdf7]);
    noir_replace(&rom->content[0xbe02], &rom->content[0xbe0b]);
//     noir_replace(&rom->content[0xefab], &rom->content[0xefb6]); // DL
//     noir_replace(&rom->content[0x3d41], &rom->content[0x3d4c]); // DL
}

/**
 * Redraws the forest, barrier, door, shop and inn signs, town wall and a few
 * other map blocks. Graphics only, and it runs after the checksum is taken: a
 * seed is the same game with it on or off.
 *
 * @param rom The rom struct
 */
static void alternate_theme(dw_rom *rom)
{
    if (!ALTERNATE_THEME(rom))
        return;

    printf("Using the alternate theme...\n");

    vpatch(rom, 0x10620,   16,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,
            0x00,  0xa5,  0x42,  0xa5,  0x00,  0x00,  0x00,  0x3c,  0x42);
    vpatch(rom, 0x116d0,   16,  0x00,  0x00,  0x00,  0x7f,  0x7f,  0x7c,  0x78,
            0x00,  0x40,  0x7f,  0x00,  0x7f,  0x7f,  0x7c,  0x78,  0x00);
    vpatch(rom, 0x116e0,   16,  0x00,  0x00,  0x00,  0xfe,  0xfe,  0x3e,  0x1e,
            0x00,  0x02,  0xfe,  0x00,  0xfe,  0xfe,  0x3e,  0x1e,  0x00);
    vpatch(rom, 0x116f0,   16,  0x00,  0x3f,  0x7f,  0x7f,  0x7f,  0x3f,  0x00,
            0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x3f);
    vpatch(rom, 0x11700,   16,  0x00,  0xfc,  0xfe,  0xfe,  0xfe,  0xfc,  0x00,
            0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0xfc);
    vpatch(rom, 0x11710,   16,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,
            0x00,  0x7f,  0x7f,  0x7f,  0x7f,  0x7f,  0x7f,  0x7f,  0x00);
    vpatch(rom, 0x11720,   16,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,  0x00,
            0x00,  0xfe,  0xfe,  0xfe,  0xfe,  0xfe,  0xfe,  0xfe,  0x00);
    vpatch(rom, 0x117f0,   16,  0xbf,  0xef,  0xfd,  0x7f,  0xc3,  0x81,  0x00,
            0x00,  0x40,  0x10,  0x02,  0x80,  0x3c,  0x7e,  0xff,  0xbf);
    vpatch(rom, 0x118e0,   16,  0x42,  0xa5,  0x5a,  0x2c,  0x34,  0x5a,  0xa5,
            0x42,  0xc3,  0xe7,  0x7e,  0x3c,  0x3c,  0x7e,  0xe7,  0xc3);
    vpatch(rom, 0x118f0,   16,  0xf3,  0xcf,  0x18,  0x22,  0x2a,  0x6a,  0x68,
            0x6b,  0xf7,  0xc0,  0x80,  0x02,  0x0a,  0x2a,  0x2b,  0x2c);
    vpatch(rom, 0x11900,   16,  0xf7,  0xfb,  0x0c,  0x42,  0x52,  0x51,  0x15,
            0xd5,  0xf7,  0x03,  0x01,  0x40,  0x50,  0x50,  0xd4,  0x34);
    vpatch(rom, 0x11910,   16,  0x68,  0x6a,  0x6a,  0x6a,  0x6a,  0x6a,  0x7f,
            0x00,  0x2b,  0x2a,  0x2a,  0x2a,  0x2a,  0x2a,  0x00,  0x00);
    vpatch(rom, 0x11920,   16,  0x15,  0x55,  0x55,  0x55,  0x55,  0x55,  0xff,
            0x00,  0xd4,  0x54,  0x54,  0x54,  0x54,  0x54,  0x00,  0x00);
    vpatch(rom, 0x11930,   16,  0x03,  0x1c,  0x23,  0x5f,  0x5f,  0x5f,  0x5f,
            0x5f,  0x00,  0x00,  0x01,  0x01,  0x01,  0x01,  0x01,  0x1f);
    vpatch(rom, 0x11940,   16,  0xc0,  0x20,  0xc0,  0xf8,  0xf8,  0xf8,  0xf8,
            0xf8,  0x00,  0x18,  0x84,  0x82,  0x82,  0x82,  0x82,  0xfa);
    vpatch(rom, 0x11950,   16,  0x5f,  0x5f,  0x5f,  0x5f,  0x2f,  0x13,  0x0c,
            0x03,  0x1f,  0x01,  0x01,  0x01,  0x01,  0x01,  0x00,  0x00);
    vpatch(rom, 0x11960,   16,  0xf8,  0xf8,  0xf8,  0xf8,  0xf0,  0xc0,  0x00,
            0xc0,  0xfa,  0x82,  0x82,  0x82,  0x84,  0x88,  0x30,  0x00);
    vpatch(rom, 0x11970,   16,  0x00,  0x7f,  0xff,  0xff,  0xc5,  0xec,  0xed,
            0xed,  0x00,  0x7f,  0x80,  0x80,  0x80,  0x80,  0x80,  0x80);
    vpatch(rom, 0x11980,   16,  0x00,  0xfe,  0xff,  0xff,  0xad,  0xa5,  0x29,
            0xad,  0x00,  0xfe,  0x01,  0x01,  0x01,  0x01,  0x01,  0x01);
    vpatch(rom, 0x11990,   16,  0xc7,  0xff,  0x7f,  0x01,  0x01,  0x01,  0x01,
            0x00,  0x80,  0x80,  0x7f,  0x01,  0x01,  0x01,  0xff,  0xff);
    vpatch(rom, 0x119a0,   16,  0xff,  0xff,  0xfe,  0x80,  0x80,  0x80,  0x80,
            0x00,  0x01,  0x01,  0xfe,  0x80,  0x80,  0x80,  0xff,  0xff);
    vpatch(rom, 0x119b0,   16,  0xff,  0xff,  0xff,  0xff,  0xf0,  0xc0,  0x80,
            0x00,  0xf0,  0xc5,  0x95,  0x50,  0x40,  0x0f,  0x3f,  0x7f);
    vpatch(rom, 0x119c0,   16,  0xff,  0xff,  0xff,  0xff,  0x0f,  0x03,  0x01,
            0x00,  0x0f,  0x53,  0x55,  0x04,  0x00,  0xf0,  0xfc,  0xfe);
    vpatch(rom, 0x119f0,   16,  0x33,  0x00,  0x48,  0x78,  0x30,  0x09,  0x8f,
            0x86,  0x00,  0x00,  0x02,  0x02,  0x00,  0x00,  0x20,  0x20);
    vpatch(rom, 0x11f30,   16,  0x00,  0x00,  0x00,  0xf8,  0xf8,  0xf8,  0xf8,
            0xf8,  0x00,  0xfe,  0x02,  0xfa,  0xfa,  0xfa,  0xfa,  0xfa);
    vpatch(rom, 0x11f70,   16,  0x00,  0x00,  0x00,  0x1f,  0x1f,  0x1f,  0x1f,
            0x1f,  0x00,  0x7f,  0x40,  0x5f,  0x5f,  0x5f,  0x5f,  0x5f);
}

/**
 * Creates a new "BEGIN A NEW QUEST" window which will contain the ROM
 * checksum
 *
 * @param rom The rom struct
 * @param crc The rom checksum
 */
static void begin_quest_checksum(dw_rom *rom, uint64_t crc)
{

    char crc_text[] = " CRC: XXXXXX";

    // This grabs the checksum
    snprintf(crc_text+6, 7, "%016"PRIX64, crc);

    //replaces the "begin new quest" window data address
    //the old address was 0x72a8. the new address is 0xc7ec.
    vpatch(rom, 0x6f8e, 2, 0xec, 0xc7);

    //our brand new "begin new quest" window
    vpatch(rom, 0xc7ec, 7,  
        0x81, //Window Options.  Selection window. 
        0x02, //Window Height.   2 blocks.
        0x18, //Window Width.    24 tiles.
        0x12, //Window Position. Y = 1 blocks, X = 2 blocks.
        0x00, //Window columns.  1 column.
        0x21, //Cursor home.     Y = 2 tiles, X = 1 tiles.
        0x8d  //Horizontal border, 5 spaces.
    );

    //Continues from above and fills out the checksum in the window
    set_text(rom, 0xc7f3, crc_text);

    //Continues after the checksum and fills in the remainder of window data.
    vpatch(rom, 0xc800, 21,
        0x88, //Horizontal border, remainder of row. (still checksum row)
        // " BEGIN A NEW QUEST"
        0x81, 0x25, 0x28, 0x2A, 0x2C, 0x31, 0x81, 0x24,
        0x81, 0x31, 0x28, 0x3a, 0x81, 0x34, 0x38, 0x28,
        0x36, 0x37,
        0x80 //Blank Space, remainder of row.
    );
}

/**
 * Disables the screen flash when spells are cast by modifying ppu calls such
 * that it is never set to black & white.
 *
 * @param rom The rom struct.
 */
static void no_screen_flash(dw_rom *rom)
{
    if (!NO_SCREEN_FLASH(rom))
        return;

    printf("Disabling screen flash for spells...\n");
    /* Change the PPUMASK writes to disable flashing during spells */
    vpatch(rom, 0x0d38e,    1,  0x18);
    vpatch(rom, 0x0db40,    1,  0x18);
}

/**
 * Adds a hook so that the original credits are skipped and you go directly to
 * the end game stat scroll.
 *
 * @param rom The rom struct
 */
static void skip_vanilla_credits(dw_rom *rom)
{
    if (SKIP_VANILLA_CREDITS(rom)) {
        printf("Skipping original credits...\n");
        add_hook(rom, JMP, 0x542b, START_DWR_CREDITS);
    }
}

/**
 * Publishes the level at which each spell is learned, for the stats screen.
 *
 * Writes one byte per spell in dw_spells order to spell_level_table, at CPU
 * $bf00 in expansion bank 4. Each is the lowest level whose stats entry has
 * that spell's bit set, or 0 if it is never learnable in this seed. The bit
 * layout matches randomize_spells(): spell j is bit (j + 8) % 16.
 *
 * The renderer needs the level as well as the timestamp: a spell learned at
 * level 1 is granted at new-game init without a level-up, so its timestamp
 * stays zero, which is also what "never learned" looks like.
 *
 * @param rom The rom struct
 */
static void write_spell_levels(dw_rom *rom)
{
    uint8_t levels[HURTMORE + 1];
    int i, j;

    for (j = HEAL; j <= HURTMORE; j++) {
        levels[j] = 0;
        for (i = 0; i < 30; i++) {
            if (rom->stats[i].spells & (1 << ((j + 8) % 16))) {
                levels[j] = i + 1;   /* stats[i] is level i+1 */
                break;
            }
        }
    }
    /* $bf00 in bank 4 is expansion offset 0x7f00. Writing an expansion address
     * directly is how credit_music.c places its music data. */
    ppatch(&rom->expansion[0x7f00], sizeof(levels), levels);
}

/**
 * Saves the game to the third adventure log every 16 steps, so a power failure
 * costs a few seconds of play. Continuing from it starts in Tantegel, as with
 * any other log, costs half the gold, is counted on the stats screen, and
 * carries on in the player's own log.
 *
 * Runs after the checksum is taken: a seed is the same game with it on or off.
 * Must follow the step counter's hooks, which it takes the place of.
 *
 * @param rom The rom struct
 */
static void autosave(dw_rom *rom)
{
    /* " ADVENTURE LOG 3" in each of the menus that can list it */
    const uint16_t menus[] = { 0x7322, 0x734b, 0x7374, 0x73ae, 0x7427, 0x7454,
                               0x7481, 0x74c1 };
    size_t i;

    if (!AUTOSAVE(rom))
        return;

    printf("Enabling Auto Save...\n");

    add_hook(rom, JSR, 0x3265, AUTOSAVE_STEP);
    add_hook(rom, JSR, 0x335f, AUTOSAVE_STEP);
    add_hook(rom, JSR, 0x33eb, AUTOSAVE_STEP);
    add_hook(rom, JSR, 0x3517, AUTOSAVE_STEP);
    add_hook(rom, JSR, 0xf8be, AUTOSAVE_CONTINUE);
    /* a new game, or a copy of a log, can only go in the first two logs */
    vpatch(rom, 0xf987, 1, 0x03);
    for (i=0; i < sizeof(menus) / sizeof(menus[0]); i++) {
        /* " AUTO SAVE      " */
        vpatch(rom, menus[i], 16, 0x81, 0x24, 0x38, 0x37, 0x32, 0x81, 0x36,
                0x24, 0x39, 0x28, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81);
    }
}

/**
 * Sets up the extra expansion banks
 *
 * @param rom The rom struct
 */
void setup_expansion(dw_rom *rom)
{
    rom->header[4] = 8; /* set to 8 PRG banks */

    /* patching various routines to keep track of statistics */
    add_hook(rom, JSR, 0x31eb, INC_BONK_CTR);
    add_hook(rom, JMP, 0xccf0, START_DWR_CREDITS);
    add_hook(rom, JSR, 0xdbb2, COUNT_SPELL_USE);
    add_hook(rom, JSR, 0xccb8, SNAPSHOT_TIMER);
    add_hook(rom, JSR, 0xe4ed, COUNT_ENCOUNTER);
    add_hook(rom, DIALOGUE, 0xe5c7, PLAYER_AMBUSHED);
    add_hook(rom, JSR, 0xe605, INC_ATTACK_CTR);
    add_hook(rom, JSR, 0xe62a, INC_CRIT_CTR);
    add_hook(rom, JSR, 0xe65a, INC_MISS_CTR);
    add_hook(rom, JSR, 0xe68a, INC_DODGE_CTR);
    add_hook(rom, DIALOGUE, 0xe89d, BLOCKED_IN_FRONT);
    add_hook(rom, JSR, 0xe98c, COUNT_WIN);
    add_hook(rom, JSR, 0xed9e, INC_ENEMY_DEATH_CTR);
    add_hook(rom, JSR, 0xeda9, INC_DEATH_CTR);
    add_hook(rom, JSR, 0xf720, INIT_SAVE_RAM);
    add_hook(rom, JSR, 0xfee0, COUNT_FRAME);

    /* Item discovery timestamps: Erdrick's Sword and Armor are written
     * straight into the packed equipment byte $be and never reach an
     * inventory slot, so they miss the SORT_INVENTORY hook that covers the
     * other eight tracked items. Each site is a 6-byte
     * "lda $be / ora #mask / sta $be"; replace it with a 3-byte JSR to a
     * routine that does the same three instructions and then records the
     * time, padding the remaining 3 bytes with NOPs. Both sites sit behind
     * an "already have it?" check, so they only run on first acquisition. */
    add_hook(rom, JSR, 0xe2a6, GRANT_ERDRICKS_SWORD);
    nop(rom, 0xe2a9, 3);
    add_hook(rom, JSR, 0xe2f6, GRANT_ERDRICKS_ARMOR);
    nop(rom, 0xe2f9, 3);

    /* Spell learn timestamps: show_spells_learned() rewrites the level-up
     * display as a loop that walks each newly learned spell, and at $eaf3 calls
     * "jsr $dbf0" to prepare that spell's name. The loop is guarded so it only
     * runs for a spell the player did not already have, which makes it exactly
     * the right place to timestamp. Retargeting its 3-byte JSR to a routine
     * that records the time and then tail-calls $dbf0 needs no NOP padding and
     * shifts no addresses. */
    add_hook(rom, JSR, 0xeaf3, RECORD_SPELL_TIME);

    /* Step counter: hook the four directional movement handlers, each of
     * which begins with the same "lda $16 / cmp #$20" pair (4 bytes).
     * Replace it with a 3-byte JSR plus a NOP to keep the instruction
     * stream aligned; step_counter performs those two instructions itself
     * before returning, and JSR/RTS leave the flags from CMP intact.
     * Only one handler runs per step, so steps are not double-counted. */
    add_hook(rom, JSR, 0x3265, STEP_COUNTER);  /* RightSynced */
    nop(rom, 0x3268, 1);
    add_hook(rom, JSR, 0x335f, STEP_COUNTER);  /* LeftSynced  */
    nop(rom, 0x3362, 1);
    add_hook(rom, JSR, 0x33eb, STEP_COUNTER);  /* DownSynced  */
    nop(rom, 0x33ee, 1);
    add_hook(rom, JSR, 0x3517, STEP_COUNTER);  /* UpSynced    */
    nop(rom, 0x351a, 1);

    /* Magic Key timestamp: the time the player first leaves the throne room
     * if they are holding a key then, otherwise the first key gained after.
     * $af1f (bank 0) is the 12-byte block in the map-load routine that sets
     * $df bit 3, "has left the throne room" - the only code that sets it, and
     * run by stairs, Return and Wings alike. THRONE_EXIT sets the bit itself.
     * $e22a is "lda $bf / cmp #$06 / bne" in the TAKE code for a key (chests
     * and search spots); $d834 is "sta $bd / inc $bf" in the key shop. */
    add_hook(rom, JSR, 0x2f1f, THRONE_EXIT);
    nop(rom, 0x2f22, 9);
    add_hook(rom, JSR, 0xe22a, KEY_FROM_CHEST);
    nop(rom, 0xe22d, 3);
    add_hook(rom, JSR, 0xd834, KEY_FROM_SHOP);
    nop(rom, 0xd837, 1);

    autosave(rom);

    bank_3_patch(rom);
    fill_expansion(rom);

    /* Must follow fill_expansion(): that writes the zeroed placeholder at
     * expansion offset 0x7f00 that this fills in. */
    write_spell_levels(rom);

    /* magic_key_row, at $bf0a in bank 4: the KEY ITEMS page also lists the
     * Magic Key, unless No Keys has taken every key out of the game. The page
     * has 10 rows, so Fighter's Ring gives way only when all 11 were acquired. Also must follow fill_expansion(). */
    rom->expansion[0x7f0a] = NO_KEYS(rom) ? 0 : 1;

    int track = mt_rand(0, track_count - 1);
    add_music(rom, track);
}



/**
 * Writes the new rom out to disk.
 *
 * @param rom The rom struct
 * @param output_file The name of the file to write to.
 * @return A boolean indicating success or failure of rom creation.
 */
static BOOL dwr_write(dw_rom *rom, const char *output_file)
{
    FILE *output;

    output = fopen(output_file, "wb");
    if (!output) {
        fprintf(stderr, "Unable to open file '%s' for writing", output_file);
        return FALSE;
    }
    fwrite(rom->header, 1, 0x10, output);
    fwrite(rom->content, 1, 0xc000, output);
    fwrite(rom->expansion, 1, 0x10000, output);
    fwrite(&rom->content[0xc000], 1, 0x8000, output);
    fclose(output);
    return TRUE;
}

/**
 * Checks any structs to ensure they are being compiled to the correct size.
 * This causes the program to error if the compiler has tried to optimize them
 * for byte-alignment. Otherwise this can cause strange errors that are hard to
 * debug.
 */
static void check_structs()
{
    assert(sizeof(dw_enemy) == 16);
}

/**
 * Randomizes a Dragon Warrior rom file
 *
 * @param input_file The name of the input file
 * @param seed The seed number to use for the random number generator
 * @param flags The flags to use for randomization options
 * @param output_dir The directory to write the new file to
 * @return A checksum for the new rom. This checksum is taken before certain
 *      options which don't affect gameplay.
 */
uint64_t dwr_randomize(const char* input_file, uint64_t seed, char *flags,
        const char *sprite_name, const char* output_dir)
{
    uint64_t crc = 0;
    char output_file[1025] = { 0 };
    dw_rom rom;

    check_structs();

    snprintf(output_file, 1024, "%s/DWRando.%"PRIu64".%s.nes", output_dir,
            seed, flags);
    printf("Using seed# %"PRIu64"\n", seed);
    printf("Using flags %s\n", flags);

    mt_init(seed);
    if (!dwr_init(&rom, input_file, flags)) {
        return 0;
    }
    rom.seed = seed;

    /* The spoiler log deliberately changes the game. Burning a draw here
     * shifts every later one, so the same seed with the flag on is a
     * different - but still reproducible - randomization, and nobody can
     * turn the log on to read the answers for a seed meant to be played
     * without it. Do NOT replace this with mt_init(seed ^ SALT): the salt
     * would be public, and generating seed^SALT with the flag on would hand
     * back the original game with an accurate spoiler. No seed initialises
     * the generator into an already-advanced state, so this has no inverse.
     * It runs after dwr_init(), which is where the flags are parsed. */
    if (SPOILER_LOG((&rom)))
        mt_rand(0, 0xffff);

    /* Clear the unused code so we can make sure it's unused */
#ifdef CLEAR_ALL_UNUSED_DATA
    memset(&rom.content[0x1314], 0xff, 0x1332 - 0x1314);
    memset(&rom.content[0x3bbe], 0xff, 0x3bdf - 0x3bbe);
    memset(&rom.content[0x6181], 0xff, 0x6194 - 0x6181);
    memset(&rom.content[0x6bc0], 0xff, 0x6bc4 - 0x6bc0);
#endif
    memset(&rom.content[0xc288], 0xff, 0xc529 - 0xc288);
    memset(&rom.content[0xc6c9], 0xff, 0xc6f0 - 0xc6c9);
    memset(&rom.content[0xc7ec], 0xff, 0xc9b5 - 0xc7ec);
    memset(&rom.content[0xf232], 0xff, 0xf35b - 0xf232);

    show_spells_learned(&rom);
    /* Must follow show_spells_learned(): that writes save_spells at 0x3fe0,
     * including the "jmp $f050" this retargets, and would overwrite the hook
     * if it ran afterwards. snapshot_spell_time records the frame counter once
     * per level-up and then continues to $f050, so every spell gained from one
     * level-up shares a timestamp - sampling the clock per spell recorded the
     * order the messages were shown in, not the order the levels were gained. */
    add_hook(&rom, JMP, 0x3fe8, SNAPSHOT_SPELL_TIME);
    other_patches(&rom);
    short_charlock(&rom);
    do_chest_flags(&rom);
    stair_shuffle(&rom);
    check_quest_items(&rom);
    map_generate_terrain(&rom);
    spike_rewrite(&rom);
    randomize_attack_patterns(&rom);
    randomize_zone_layout(&rom);
    randomize_zones(&rom);
    randomize_shops(&rom);
    progressive_equipment(&rom);
    randomize_growth(&rom);
    randomize_spells(&rom);
    update_drops(&rom);
    update_mp_reqs(&rom);
    lower_xp_reqs(&rom);
    update_enemy_hp(&rom);
    dwr_fighters_ring(&rom);
    dwr_death_necklace(&rom);
    dwr_menu_wrap(&rom);
    dwr_speed_hacks(&rom);
    open_charlock(&rom);
    chaos_mode(&rom);
    no_keys(&rom);
    cursed_princess(&rom);
    threes_company(&rom);
    scared_metal_slimes(&rom);
    support_2_byte_xp_gold(&rom);
    torch_in_battle(&rom);
    repel_mods(&rom);
    permanent_torch(&rom);
    permanent_radiant(&rom);
    tablet_cave_torch(&rom);
    rotate_dungeons(&rom);
    /* Must follow every function that can still rewrite a chest - notably
     * open_charlock() and no_keys() - or the guarantee can be overwritten
     * afterwards. Must precede treasure_guards(), so the guards are chosen
     * from the contents the player will actually find. */
    guarantee_gold_chest(&rom);
    treasure_guards(&rom);
    oops_all_treasure_guards(&rom);
    sorted_inventory(&rom);
    summer_sale(&rom);
    progressive_prices(&rom);    /* after summer_sale(), which can reorder */
    modify_run_rate(&rom);
    dwr_token_dialogue(&rom);

    modern_spell_names(&rom);
    randomize_music(&rom);
    disable_music(&rom);
    throne_room_bridge(&rom);    /* after the music functions */

    no_numbers(&rom);
    invisible_hero(&rom);
    invisible_npcs(&rom);
    death_counter(&rom);
    new_run_code(&rom);

    crc = crc64(0, rom.content, 0x10000);

    begin_quest_checksum(&rom, crc);

    update_title_screen(&rom);
    no_screen_flash(&rom);

    /* reseed the RNG so the rest isn't deterministic */
    mt_init(time(NULL));

    skip_vanilla_credits(&rom);
    setup_expansion(&rom);
    winter_theme(&rom, sprite_name);
    sprite(&rom, sprite_name);
    invisible_npcs(&rom); // in case the custom sprite also changed NPCS.
    noir_mode(&rom);
    alternate_theme(&rom);

    printf("Checksum: %016"PRIx64"\n", crc);
    if (!dwr_write(&rom, output_file)) {
        return 0;
    }
    if (SPOILER_LOG((&rom))) {
        /* Written last, so it reports the chests, search spots and locations
         * the player will actually find - open_charlock() and no_keys() both
         * rewrite chest contents late in the run above. */
        char spoiler_file[1025] = { 0 };

        snprintf(spoiler_file, 1024, "%s/DWRando.%"PRIu64".%s.spoiler.txt",
                output_dir, seed, flags);
        if (dwr_write_spoiler(&rom, crc, spoiler_file)) {
            printf("Wrote spoiler log to %s\n", spoiler_file);
        } else {
            fprintf(stderr, "Unable to write the spoiler log to %s\n",
                    spoiler_file);
        }
    }
    free(rom.header);
    free(rom.expansion);
    return crc;
}
