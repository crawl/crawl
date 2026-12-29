#pragma once

#include <set>

#include "macros.h"

// Character info has its own top-level tag, mismatching majors don't break
// compatibility there.
// DO NOT BUMP THIS UNLESS YOU KNOW WHAT YOU'RE DOING. This would break
// the save browser across versions, possibly leading to overwritten games.
// It's only there in case there's no way out.
#define TAG_CHR_FORMAT 0
COMPILE_CHECK(TAG_CHR_FORMAT < 256);

// Let CDO updaters know if the syntax changes.
// Really, really, REALLY _never_ ever bump this and clean up old #ifdefs
// in a single commit, please. Making clean-up and actual code changes,
// especially of this size, separated is vital for sanity.
#ifndef TAG_MAJOR_VERSION
#define TAG_MAJOR_VERSION 34
#endif
COMPILE_CHECK(TAG_MAJOR_VERSION < 256);

// Minor version will be reset to zero when major version changes.
enum tag_minor_version
{
    // When removing support for old minors, increment TAG_MINOR_INVALID for
    // each minor version removed, so that enum values for newer minors do not
    // change value (which would probably be disastrous). There's a test case
    // in test_tag-version.h that will do some sanity checks for this.
    TAG_MINOR_INVALID = -1,
    TAG_MINOR_RESET,               // Minor tags were reset
#if TAG_MAJOR_VERSION == 34
    TAG_MINOR_BRANCHES_LEFT,       // Note the first time branches are left
    TAG_MINOR_VAULT_LIST,          // Don't try to store you.vault_list as prop
    TAG_MINOR_TRAPS_DETERM,        // Searching for traps is deterministic.
    TAG_MINOR_ACTION_THROW,        // Store base type of throw objects.
    TAG_MINOR_TEMP_MUTATIONS,      // Enable transient mutations
    TAG_MINOR_AUTOINSCRIPTIONS,    // Artefact inscriptions are added on the fly
    TAG_MINOR_UNCANCELLABLES,      // Restart uncancellable questions upon save load
    TAG_MINOR_DEEP_ABYSS,          // Multi-level abyss
    TAG_MINOR_COORD_SERIALIZER,    // Serialize coord_def as int
    TAG_MINOR_REMOVE_ABYSS_SEED,   // Remove the abyss seed.
    TAG_MINOR_REIFY_SUBVAULTS,     // Save subvaults with level for attribution
    TAG_MINOR_VEHUMET_SPELL_GIFT,  // Vehumet gift spells instead of books
    TAG_MINOR_LUA_DUMMY_0,         // dummy to unbreak util/gen-luatags.pl
    TAG_MINOR_LUA_DUMMY_1,         // dummy to unbreak util/gen-luatags.pl
    TAG_MINOR_LUA_DUMMY_2,         // dummy to unbreak util/gen-luatags.pl
    TAG_MINOR_LUA_DUMMY_3,         // dummy to unbreak util/gen-luatags.pl
    TAG_MINOR_0_11,                 // 0.11 final saves
    TAG_MINOR_0_12,                // (no change)
    TAG_MINOR_BATTLESPHERE_MID,    // Monster battlesphere (mid of creator)
    TAG_MINOR_MALMUTATE,           // Convert Polymorph to Malmutate on old monsters
    TAG_MINOR_VEHUMET_MULTI_GIFTS, // Vehumet can offer multiple spells at once
    TAG_MINOR_ADD_ABYSS_SEED,      // Reinstate abyss seed. Mistakes were made.
    TAG_MINOR_COMPANION_LIST,      // Added companion list
    TAG_MINOR_INCREMENTAL_RECALL,  // Made recall incremental
    TAG_MINOR_GOD_GIFT,            // Remove {god gift} from inscriptions.
    TAG_MINOR_NOME_NO_MORE,        // Remove unused gnome variable.
    TAG_MINOR_NO_SPLINT,           // Remove splint mail
    TAG_MINOR_ORIG_MONNUM,         // orig_monnum is type rather than type+1.
    TAG_MINOR_SPRINT_SCORES,       // Separate score lists for each sprint map
    TAG_MINOR_FOOD_AUTOPICKUP,     // Separate meat, fruit, others in \ menu.
    TAG_MINOR_LORC_TEMPERATURE,    // Save lava orc temperature
    TAG_MINOR_GARGOYLE_DR,         // Gargoyle damage reduction
    TAG_MINOR_TRAVEL_ALLY_PACE,    // Pace travel to slowest ally setting
    TAG_MINOR_AUTOMATIC_MANUALS,   // Manuals are now always studied
    TAG_MINOR_RM_GARGOYLE_DR,      // Gargoyle DR is redundant.
    TAG_MINOR_STAT_ZERO,           // Stat zero doesn't cause death.
    TAG_MINOR_BOX_OF_BEASTS_CHARGES, // Box of Beasts counts its charges.
    TAG_MINOR_WAR_DOG_REMOVAL,     // War dogs become wolves, then disappear
    TAG_MINOR_CANARIES,            // Canaries in save files.
    TAG_MINOR_CHIMERA_GHOST_DEMON, // Use ghost demon
    TAG_MINOR_MONSTER_PARTS,       // Flag the presence of ghost_demon (and more)
    TAG_MINOR_OPTIONAL_PARTS,      // Make three big monster structs optional.
    TAG_MINOR_SHORT_SPELL_TYPE,    // Spell types changed to short instead of byte
    TAG_MINOR_FORGOTTEN_MAP,       // X^F can be undone.
    TAG_MINOR_CONTAM_SCALE,        // Scale the magic contamination by a factor of 1000
    TAG_MINOR_SUMMONER,            // Store summoner data.
    TAG_MINOR_STAT_MUT,            // Flag for converting stat mutations
    TAG_MINOR_MAP_ORDER,           // map_def::order added to des cache
    TAG_MINOR_FIXED_CONSTRICTION,  // Corrected a constricting marshalling bug.
    TAG_MINOR_SEEDS,               // Per-game seeds for deterministic stuff.
    TAG_MINOR_ABYSS_BRANCHES,      // Spawn abyss monsters from other branches.
    TAG_MINOR_BRANCH_ENTRY,        // Store branch entry point (rather than just depth).
    TAG_MINOR_16_BIT_TABLE,        // Increase the limit for CrawlVector/HashTable to 65535.
    TAG_MINOR_ABIL_1000,           // Start god ability enums at 1000.
    TAG_MINOR_CLASS_HP_0,          // Base class maxhp at 0.
    TAG_MINOR_NOISES,              // Save incompat recovery wrt ATTR_NOISES.
    TAG_MINOR_ABIL_GOD_FIXUP,      // Movement of some non-god-specific abils.
    TAG_MINOR_NEMELEX_DUNGEONS,    // Make nemelex not give/track decks of dungeons.
    TAG_MINOR_DEMONSPAWN,          // Save compat wrt demonspawn enemies.
    TAG_MINOR_EVENT_TIMERS,        // "Every 20 turn" effects are less deterministic.
    TAG_MINOR_EVENT_TIMER_FIX,     // Correct event timers in transferred games
    TAG_MINOR_MONINFO_ENERGY,      // Energy usage in monster_info
    TAG_MINOR_BOOK_ID,             // Track spellbooks you've identified
    TAG_MINOR_MISC_SHOP_CHANGE,    // Wand and gadget shops merged
    TAG_MINOR_HORN_GERYON_CHANGE,  // Horn of geryon changed to an xp-evoker
    TAG_MINOR_NEMELEX_WEIGHTS,     // Nemelex deck weighting removed
    TAG_MINOR_UNSEEN_MONSTER,      // Invis indicators for monsters going from seen to unseen
    TAG_MINOR_MR_ITEM_RESCALE,     // Rescaled MR property on items.
    TAG_MINOR_MANGROVES,           // Turn all mangroves into trees.
    TAG_MINOR_FIX_FEAT_SHIFT,      // Fix feature shifts from the last tag.
    TAG_MINOR_FUNGUS_FORM,         // Removed confusing touch duration from fungus form.
    TAG_MINOR_STEALTH_RESCALE,     // Item properties: rescaled Stealth, removed Hunger.
    TAG_MINOR_ATTACK_DESCS,        // Added attacks to monster_info.
    TAG_MINOR_BRIBE_BRANCH,        // Bribe branch tracking
    TAG_MINOR_CLOUD_OWNER,         // Track owners of clouds in map knowledge
    TAG_MINOR_NO_POTION_HEAL,      // Made MUT_NO_POTION_HEAL a normal bad mutation.
    TAG_MINOR_DIET_MUT,            // Remove carnivore/herbivore muts from random generation.
    TAG_MINOR_SAGE_REMOVAL,        // Removed the Sage card and status.
    TAG_MINOR_CALC_UNRAND_REACTS,  // Compute you.unrand_reacts on load
    TAG_MINOR_SAPROVOROUS,         // Remove Saprovorous from several species
    TAG_MINOR_CE_HA_DIET,          // Remove intrinsic diet muts from Ce & Ha
    TAG_MINOR_NO_POT_FOOD,         // Remove Royal Jellies & Ambrosia
    TAG_MINOR_ROT_IMMUNITY,        // Make rot immunity an intrinsic mutation.
    TAG_MINOR_FOUL_STENCH,         // Remove Saprovore from the Foul Stench DS Facet
    TAG_MINOR_FOOD_PURGE,          // Cleaning up old types of food.
    TAG_MINOR_FOOD_PURGE_AP_FIX,   // Correctly carry over old fruit autopickup.
    TAG_MINOR_WEIGHTLESS,          // Removal of player burden.
    TAG_MINOR_DS_CLOUD_MUTATIONS,  // Change Ds conservation muts to cloud immunities.
    TAG_MINOR_FRIENDLY_PICKUP,     // Remove the friendly_pickup setting.
    TAG_MINOR_STICKY_FLAME,        // Change the name of you.props "napalmer" & "napalm_aux"
    TAG_MINOR_SLAYRING_PLUSES,     // Combine Acc/Dam on rings of slaying and artefacts.
    TAG_MINOR_MERGE_EW,            // Combine enchant weapons scrolls.
    TAG_MINOR_WEAPON_PLUSES,       // Combine to-hit/to-dam enchantment on weapons.
    TAG_MINOR_SAVE_TERRAIN_COLOUR, // Save colour in terrain-change markers.
    TAG_MINOR_REMOVE_BASE_MP,      // Remove base MP bonus.
    TAG_MINOR_METABOLISM,          // Remove random fast/slow meta mutations
    TAG_MINOR_RU_SACRIFICES,       // Store Ru sacrifices in an array for coloration
    TAG_MINOR_IS_UNDEAD,           // Remove the old "is_undead" player field
    TAG_MINOR_REMOVE_MON_AC_EV,    // Remove the old "ac" & "ev" monster fields
    TAG_MINOR_DISPLAY_MON_AC_EV,   // Marshall & unmarshall ac/ev in monster_info
    TAG_MINOR_PLACE_UNPACK,        // Some packed places are level_ids.
    TAG_MINOR_NO_JUMP,             // Removal of jump-attack.
    TAG_MINOR_MONSTER_SPELL_SLOTS, // Introduce monster spell slot flags/freqs
    TAG_MINOR_ARB_SPELL_SLOTS,     // Arbitrary number of monster spell slots.
    TAG_MINOR_CUT_CUTLASSES,       // Turn crummy cutlasses into real rapiers.
    TAG_MINOR_NO_GHOST_SPELLCASTER,// Remove an unused field in ghost_demon
    TAG_MINOR_MID_BEHOLDERS,       // you.beholders and fearmongers store mids
    TAG_MINOR_REMOVE_ITEM_COLOUR,  // don't store item colour as state
    TAG_MINOR_CORPSE_CRASH,        // don't crash when loading corpses
    TAG_MINOR_INIT_RND,            // initialize rnd in more places
    TAG_MINOR_RING_PLUSSES,        // don't generate +144 rings
    TAG_MINOR_BLESSED_WPNS,        // Remove blessed long blade base types
    TAG_MINOR_MON_COLOUR_LOOKUP,   // monster colour lookup when possible
    TAG_MINOR_CONSUM_APPEARANCE,   // Stop storing item appearance in .plus
    TAG_MINOR_NEG_IDESC,           // Fix a sign conversion error
    TAG_MINOR_GHOST_ENERGY,        // ghost_demon has move_energy field
    TAG_MINOR_TENTACLE_MID,        // Use mids for tentacle code
    TAG_MINOR_CORPSE_COLOUR,       // Fix corpses with invalid colour.
    TAG_MINOR_MANGLE_CORPSES,      // Turn NEVER_HIDE corpses into MANGLED_CORPSEs
    TAG_MINOR_ZOT_OPEN,            // Don't store whether you opened Zot
    TAG_MINOR_EXPLORE_MODE,        // Store whether you are in explore mode
    TAG_MINOR_RANDLICHES,          // Liches are now GHOST_DEMONs
    TAG_MINOR_ISFLAG_HANDLED,      // Game tracks which items player has handled
    TAG_MINOR_SHOP_HACK,           // The shop hack is dead!
    TAG_MINOR_STACKABLE_EVOKERS,   // XP evokers stack
    TAG_MINOR_REALLY_16_BIT_VEC,   // CrawlVector size really saved as 16-bit
    TAG_MINOR_FIX_8_BIT_VEC_MAX,   // Fix up bad CrawlVector max size
    TAG_MINOR_TRACK_BANISHER,      // Persist the name of the last thing that banished the player
    TAG_MINOR_SHOALS_LITE,         // Remove deep water from old Shoals
    TAG_MINOR_FIX_EXPLORE_MODE,    // Fix char selection screen on old versions
    TAG_MINOR_UNSTACKABLE_EVOKERS, // XP evokers no longer stack
    TAG_MINOR_NO_NEGATIVE_VULN,    // Remove negative energy vulnerability
    TAG_MINOR_MAX_XL,              // Store max XL instead of hardcoding it
    TAG_MINOR_NO_RPOIS_MINUS,      // Remove rPois- artefacts
    TAG_MINOR_XP_PENANCE,          // Let gods other than Ash use xp penance
    TAG_MINOR_SPIT_POISON,         // Give Nagas MUT_SPIT_POISON
    TAG_MINOR_REAL_MUTS,           // Give some species proper mutations
    TAG_MINOR_NO_FORLORN,          // Remove Forlorn mutation
    TAG_MINOR_MP_WANDS,            // Make MP wands a single-level mutation
    TAG_MINOR_TELEPORTITIS,        // Rescale teleportitis on artefacts
    TAG_MINOR_ROTTING,             // Remove rot-over-time
    TAG_MINOR_STAT_ZERO_DURATION,  // Stat zero uses a duration
    TAG_MINOR_INT_REGEN,           // hp/mp regen are ints
    TAG_MINOR_NAGA_METABOLISM,     // nagas have slow metabolism
    TAG_MINOR_BOOL_FLIGHT,         // flight is just a bool
    TAG_MINOR_STAT_LOSS_XP,        // Stat loss recovers with XP
    TAG_MINOR_DETERIORATION,       // 2-level deterioration mutation
    TAG_MINOR_RU_DELAY_STACKING,   // Let Ru delay timers stack again
    TAG_MINOR_NO_TWISTER,          // Remove ARTP_TWISTER
    TAG_MINOR_NO_ZOTDEF,           // remove zotdef, along with zot_points and zotdef_wave_name
    TAG_MINOR_SAVED_PIETY,         // allowed good-god piety to survive through an atheist period
    TAG_MINOR_GHOST_SINV,          // marshall ghost_demon sinv
    TAG_MINOR_ID_STATES,           // turn item_type_id_state_type into a bool
    TAG_MINOR_MON_HD_INFO,         // store player-known monster HD info
    TAG_MINOR_NO_LEVEL_FLAGS,      // remove a field of env
    TAG_MINOR_EXORCISE,            // liches, a. liches, & spellforged servitors are no longer ghost_demons
    TAG_MINOR_BLINK_MUT,           // 1-level blink mutation
    TAG_MINOR_RUNE_TYPE,           // runes became a base type
    TAG_MINOR_ZIGFIGS,             // let characters from before ziggurat changes continue zigging
    TAG_MINOR_RU_PIETY_CONSISTENCY,// make Ru piety constant once determined.
    TAG_MINOR_SAC_PIETY_LEN,       // marshall length with sacrifice piety
    TAG_MINOR_MULTI_HOLI,          // Turn monster holiness into a bitfield.
    TAG_MINOR_SHOPINFO,            // ShopInfo has a real shop
    TAG_MINOR_UNSHOPINFO,          // Fixup after revert of previous
    TAG_MINOR_UNUNSHOPINFO,        // Restoration of the tag two before
    TAG_MINOR_MESSAGE_REPEATS,     // Rewrite the way message repeats work
    TAG_MINOR_GHOST_NOSINV,        // don't marshall ghost_demon sinv
    TAG_MINOR_NO_DRACO_TYPE,       // don't marshall mon-info draco_type
    TAG_MINOR_DEMONIC_SPELLS,      // merge demonic spells into magical spells
    TAG_MINOR_MUMMY_RESTORATION,   // remove mummy self-restoration ability
    TAG_MINOR_DECUSTOM_CLOUDS,     // remove support for custom clouds
    TAG_MINOR_PAKELLAS_WRATH,      // fix Pakellas passive wrath not expiring
    TAG_MINOR_GLOBAL_BR_INFO,      // move global branch info to a reserved location
    TAG_MINOR_SPIT_POISON_AGAIN,   // Make Naga poison spit a 2-level mutation.
    TAG_MINOR_HIDE_TO_SCALE,       // Rename dragon hides to scales.
    TAG_MINOR_NO_PRIORITY,         // Remove CHANCE priority in map definitions.
    TAG_MINOR_MOTTLED_REMOVAL,     // Mottled dracos get breathe fire
    TAG_MINOR_NEMELEX_WRATH,       // Nemelex loses the passive wrath component
    TAG_MINOR_SLIME_WALL_CLEAR,    // Turn existing Slime:$ walls clear, so they'll be removed on TRJ death.
    TAG_MINOR_FOOD_PURGE_RELOADED, // The exciting sequel, removing pizza/jerky.
    TAG_MINOR_ELYVILON_WRATH,      // Make Elyvilon wrath expire with XP gain.
    TAG_MINOR_DESOLATION_GLOBAL,   // Recover from saves where desolation is incorrectly marked as global
    TAG_MINOR_NO_MORE_LORC,        // Don't save lava orc temperature (or anything else). LO/Dj removal.
    TAG_MINOR_NO_ITEM_TRANSIT,     // Remove code to transit items across levels.
    TAG_MINOR_TOMB_HATCHES,        // Use fixed-destination hatches in Tomb.
    TAG_MINOR_TRANSPORTERS,        // Transporters and position marker changes.
    TAG_MINOR_SPIT_POISON_AGAIN_AGAIN, // save compat issues for TAG_MINOR_SPIT_POISON_AGAIN.
    TAG_MINOR_TRANSPORTER_LANDING, // Transporters landing site features.
    TAG_MINOR_STATLOCKED_GNOLLS,   // Gnolls have stats locked at 7/7/7.
    TAG_MINOR_LIGHTNING_ROD_XP_FIX, // Set XP debt for partially used l. rods.
    TAG_MINOR_LEVEL_XP_INFO,       // Track XP gain by level.
    TAG_MINOR_LEVEL_XP_INFO_FIX,   // Fix orb spawn XP tracking.
    TAG_MINOR_FOLLOWER_TRANSIT_TIME, // Handle updating lost_ones after placing.
    TAG_MINOR_GNOLLS_REDUX,        // Handle Gnolls that always train all skills and no stat lock.
    TAG_MINOR_TRAINING_TARGETS,    // training targets for skills
    TAG_MINOR_XP_SCALING,          // scale exp_available and total_experience
    TAG_MINOR_NO_ACTOR_HELD,       // Remove actor.held.
    TAG_MINOR_GOLDIFY_BOOKS,       // Spellbooks disintegrate when picked up, like gold/runes/orbs
    TAG_MINOR_VETO_DISINT,         // Replace veto_disintegrate map markers
    TAG_MINOR_LEVEL_XP_VAULTS,     // XP tracking now tracks vaults, not spawns.
    TAG_MINOR_REVEAL_TRAPS,        // All traps generate known
    TAG_MINOR_GAUNTLET_TRAPPED,    // It was briefly possible to get trapped in a specific gauntlet map.
    TAG_MINOR_REMOVE_DECKS,        // Decks are no more
    TAG_MINOR_GAMESEEDS,           // Game seeds + rng state saved
    TAG_MINOR_YELLOW_DRACONIAN_RACID, // Change yellow draconians' rAcid fake mutation to a true mutation.
    TAG_MINOR_THROW_CONSOLIDATION, // Throwing brands consolidated
    TAG_MINOR_VAMPIRE_NO_EAT,      // Decouple Vampires from the food system
    TAG_MINOR_SINGULAR_THEY,       // Add singular they pronouns
    TAG_MINOR_ABYSS_UNIQUE_VAULTS, // Separate abyss vault tracking from main dungeon
    TAG_MINOR_INCREMENTAL_PREGEN,  // save tracks whether the game is an incremental pregen game
    TAG_MINOR_NO_SUNLIGHT,         // Removal of Fedhas' Sunlight
    TAG_MINOR_POSITIONAL_MAGIC,    // Positional attack magic overhaul
    TAG_MINOR_GHOST_MAGIC,         // Ghost update for positional magic
    TAG_MINOR_MORE_GHOST_MAGIC,    // Update already placed ghosts for positional magic
    TAG_MINOR_DUMMY_AGILITY,       // Convert garbage "agility" potions into stab
    TAG_MINOR_TRACK_REGEN_ITEMS,   // Regen items take effect only after maxhp is reached
    TAG_MINOR_MORGUE_SCREENSHOTS,  // Screenshots morgue section
    TAG_MINOR_UNSTACK_TREMORSTONES, // Unstack tins of tremorstones
    TAG_MINOR_MONSTER_TYPE_SIZE,   // Consistently marshall monster_type enums
    TAG_MINOR_SHAFT_CARD,          // Remove the Shaft card
    TAG_MINOR_LOAF_BUST,           // Remove rations, eating, and hunger mechanics
    TAG_MINOR_REVEALED_TRAPS,      // No skill check to spot traps
    TAG_MINOR_BARDING_MERGE,       // Merge naga and centaur bardings.
    TAG_MINOR_MERGE_VETOES,        // Merge veto tags in vaults
    TAG_MINOR_APPENDAGE,           // Change beastly appendage
    TAG_MINOR_REALLY_UNSTACK_EVOKERS, // Unstack all evokers
    TAG_MINOR_SETPOLY,             // Despoiler polymorph wands
    TAG_MINOR_GOLDIFY_MANUALS,     // Move manuals out of the inventory
    TAG_MINOR_UNCURSE,             // Remove curses from items
    TAG_MINOR_NEW_ASHENZARI,       // New Ashenzari
    TAG_MINOR_COMPRESS_BADMUTS,    // Reduce some mutations to 2 levels
    TAG_MINOR_NEW_TREES,           // New tree types
    TAG_MINOR_DISEASE,             // Turn disease into a normal duration
    TAG_MINOR_BOOK_UNID,           // Remove book ID.
    TAG_MINOR_EVOLUTION_XP,        // Invert the meaning of ATTR_EVOL_XP.
    TAG_MINOR_ZOT_ENTRY_FIXUP,     // Fixup Zot branch entry for shorter Depths
    TAG_MINOR_VORTEX_POWER,        // Store polar vortex power on cast.
    TAG_MINOR_CUT_STRICT_NEUTRAL,  // Merge strict_neutral with good_neutral
    TAG_MINOR_SPLIT_HELL_GATE,     // Split "enter" and "leave branch" features.
    TAG_MINOR_MOSTLY_REMOVE_AMMO,  // Remove most aspects of launcher ammo.
    TAG_MINOR_METEORAN_ENUM,       // Fix misordered enums.
    TAG_MINOR_MY_ENUM,             // Fix more misordered enums.
    TAG_MINOR_WAND_SETS,           // Initialise wand generation sets.
    TAG_MINOR_ABYSS_SEVEN,         // Deepen the abyss to 7 floors.
    TAG_MINOR_REMOVE_CT_SKILLS,    // Remove the very long-unused ct skills.
    TAG_MINOR_MERGE_RANGED,        // Merge all ranged weapon skills together.
    TAG_MINOR_RECOMPRESS_BADMUTS,  // Reduce some more mutations to 2 levels.
    TAG_MINOR_SPAWN_RATE,          // Remove the env.spawn_random_rate field.
    TAG_MINOR_REMOVE_AK,           // Remove Abyssal Knight.
    TAG_MINOR_BUTTERSUMMONS,       // Alternate ?butt with ?summ, not ?fog.
    TAG_MINOR_WU_ABILITIES,        // Make Lunge and Whirlwind Abil, not Invok
    TAG_MINOR_MORE_WAYPOINTS,      // Increase the number of allowed waypoints.
    TAG_MINOR_GENERATED_MISC,      // Track generated misc item types.
    TAG_MINOR_SAVE_TERRAIN_FLAVOUR, // Save flavour in terrain-change markers.
    TAG_MINOR_DJ_SPLIT,            // Make Djinn use all magic skills.
    TAG_MINOR_TALISMANS,           // Add talismans and indefinite transforms.
    TAG_MINOR_SHAPESHIFTING,       // Add Shapeshifting skill.
    TAG_MINOR_LANGUAGE_FIX,        // Remove some outdated language.
    TAG_MINOR_SLENGU,              // Split tengu mutations.
    TAG_MINOR_GLASS_EYES,          // Fixup paralysis gaze to vitrifying gaze.
    TAG_MINOR_SAVE_TALISMANS,      // Store the in-use talisman.
    TAG_MINOR_NO_SPECIAL_ENERGY,   // Remove some unused monster energy types.
    TAG_MINOR_MON_SH_INFO,         // Store SH in mon-info.
    TAG_MINOR_RAMPAGE_HEAL,        // Adjust Armataur mutations for healpage.
    TAG_MINOR_GEMS,                // Add gems.
    TAG_MINOR_ALCHEMY_MERGER,      // Poison magic and transmuations merged.
    TAG_MINOR_UNTRAVEL_ALLY_PACE,  // Cut pace travel to slowest ally setting
    TAG_MINOR_REMOVE_MONSTER_XP,   // Remove the experience member from monster
    TAG_MINOR_NO_INCREMENTAL_RECALL, // Remove incremental recall and make instant again
    TAG_MINOR_APOSTLE_DATA,        // Convert apostles to using custom structs instead of props
    TAG_MINOR_XP_CONTRIBUTE_FIXUP, // Removes the 2x multiplier for player XP contribution
    TAG_MINOR_GHOST_UMBRAS,        // Allow ghost demons to have umbras.
    TAG_MINOR_NO_CONSTRICTION_DUR, // Remove duration parameter from constriction tracking
    TAG_MINOR_NEW_DRACONIAN_BREATH, // Add charges to draconian breaths, revamp effects
    TAG_MINOR_COGLIN_NO_JEWELLERY, // Remove all jewellery from Coglins
    TAG_MINOR_TALISMANS_SEEN,      // Keep track of seen talismans
    TAG_MINOR_FIX_APOSTLE_DAMAGE,  // Fix damage tracking of banished apostles
    TAG_MINOR_MON_AURA_REFACTORING,// Mark enchantments from passive auras in mon_enchant
    TAG_MINOR_GRAVE_CLAW_CHARGES,  // Add stockpiling of Grave Claw charges
    TAG_MINOR_ENDLESS_DIVINE_SHIELD, // Make Divine Shield not expire with time
    TAG_MINOR_NEGATIVE_DIVINE_SHIELD, // Fix negative Divine Shield charges
    TAG_MINOR_MAKHLEB_REVAMP,      // Handle backend of giving existing Makh worshippers mark options
    TAG_MINOR_NO_FAKE_ABJ,         // Remove ENCH_FAKE_ABJURATION
    TAG_MINOR_ADD_FORGECRAFT,      // Add Forgecraft skill by replacing unused Transmutations
    TAG_MINOR_REFACTOR_CHANNEL_SPELLS, // Refactor tracking of channelled spells
    TAG_MINOR_SIMPLIFY_ID,         // Crunch all item identification flags into just one
    TAG_MINOR_STACKABLE_EVOKERS_TWO, // XP evokers stack for a recharge speed boost
    TAG_MINOR_EQUIP_SLOT_REWRITE,  // Convert all player equipment handling over to a new system
    TAG_MINOR_REMOVE_STAT_DRAIN,   // Remove all stat draining
    TAG_MINOR_SIMPLIFY_STAT_ZERO,  // Simplify stat-zero to permaslow with no duration
    TAG_MINOR_REMOVE_VAMPIRES,     // Remove the player vampire species
    TAG_MINOR_SPECTRAL_DUAL_WIELDING, // Allow having multiple spectral weapons out at the same time
    TAG_MINOR_SPECIFY_EXP,         // Specify monster EXP in yaml rather than calculating from HD
    TAG_MINOR_GHOST_MOVE_SPEED_FIX,// Fixup move speed of old spriggan/naga/barachi ghosts
    TAG_MINOR_COMPRESS_MAPPING,    // Reduce another mutation to 2 levels
    TAG_MINOR_FRENZY_FIXUP,        // Don't pair frenzy with haste and might
    TAG_MINOR_GHOST_WILLPOWER,     // Allow specifying willpower for ghost_demons (and player ghosts)
    TAG_MINOR_BANES,               // Added Banes
    TAG_MINOR_TEMP_MUT_KILLS,      // Change how temp mutations are cured
    TAG_MINOR_CONTAM_PERCENT,      // Rescale internal values for magic contamination
    TAG_MINOR_ZOT_ORB_ROTATION,    // Add multiple rotating orb monster types to Zot
    TAG_MINOR_GHOST_TITLE,         // Store ghost titles instead of generating them
    TAG_MINOR_ZOT_ORB_MEMORY,      // Fix whether the player has learned the Zot orb type not being saved
    TAG_MINOR_CONSUMABLE_INV,      // Split gear and consumable inventory, adding much inventory space.
    TAG_MINOR_EQUIP_TALISMAN,      // Make talismans equipment you put on.
    TAG_MINOR_EXCLUSIVE_ROLLPAGE,  // Don't give inhibited regen mutation to rollpage characters.
    TAG_MINOR_ATTACK_ACTION_COUNTS, // Add tracking for attack action count sources
    TAG_MINOR_ACCURATE_INVIS_INDICATORS, // Invis indicators now always show at the monsters position
    TAG_MINOR_FIX_BLOOD_KNOWLEDGE, // Add blood rotation to map knowledge so out of sight changes aren't leaked
    TAG_MINOR_BRANCH_UNIQ_MAPS,    // buniq_* tags for "only once per branch" vault groups
    TAG_MINOR_TRACK_ORIGIN_LEVEL,  // Track the original level on which a monster was generated
    TAG_MINOR_FIX_POLAR_VORTEX_INFO_LEAK, // Don't leak whether the polar vortex caster has moved or gone
    TAG_MINOR_CONSTRICTED_TYPE,    // Refactor saving of constriction type on actors
    TAG_MINOR_LUA_5_4,             // Upgrade from Lua 5.1 to Lua 5.4.
    TAG_MINOR_PIETY_LOGGING,       // Log piety events
    TAG_MINOR_MONINFO_CLEANUP,     // Stop marshalling some unused info and start marshalling some overlooked info
    TAG_MINOR_FIX_HELLFIRE_MORTAR_LAVA_DURATION, // Fix lava from the hellfire mortar spell not lasting long enough
    TAG_MINOR_FIX_PERMANENT_HELLFIRE_MORTAR, // Timeout permanent hellfire mortar lava
    TAG_MINOR_NO_TRAP_DEF,         // Remove vestigal uses trap_def and refactor trap handling
    TAG_MINOR_TERRAIN_CHANGE_MID,  // Marshall terrain change origin mids as int instead of shorts
    TAG_MINOR_REFACTOR_MALIGN_MARKER,   // Refactor handling of map_malign_gateway_marker
    TAG_MINOR_REMOVE_MORTAR_MARKERS, // Remove map_hellfire_mortar_lava_marker and refactor again
    TAG_MINOR_FIX_VENGEANCE_CLEANUP, // Fix a crash when changing levels due to old vengeance targets
    TAG_MINOR_FLAVOUR_KNOWLEDGE,   // Save player knowledge of feature flavour
    TAG_MINOR_REMOVE_PIETY_DECAY,  // Remove piety decay and hysteresis mechanics
    TAG_MINOR_TREE_POSITIONS,      // Save tree positions for forest vines
    TAG_MINOR_DANGLING_CONSTRICTION, // Fix recalled companions leaving dangling constriction state
    TAG_MINOR_EXEGESIS_HIDDEN,     // Divine exegesis gets a separate list of hidden spells
    TAG_MINOR_FIX_DOOR_INFO_LEAK,  // Don't leak whether an out of view door has been covered in temporary terrain
    TAG_MINOR_SWIFTNESS_REFACTOR,  // Split swiftness's backlash into DUR_ANTISWIFT
    TAG_MINOR_MAX_PIETY_LOGGING,   // Separately log stepdown events and max piety wastage
    TAG_MINOR_INVIS_REFORM,        // Improve player tracking of invisible monsters
    TAG_MINOR_LURKER_MONSTERS,     // Add support for lurker monsters
    TAG_MINOR_FIX_UNCANCELS,       // Fix monsters sometimes getting their turn before the effect of the players action
    TAG_MINOR_MIMIC_PROP,          // Move flag for mimics from env.level_map_mask to env.pgrid
    TAG_MINOR_MON_ATTACK_DEF_RANGE,// Add 'range' and 'cleaving' members to mon_attack_def
    TAG_MINOR_FORGET_MONSTERS,     // Forget stale monster memories.
    TAG_MINOR_BASE_TRAINING_TARGETS, // Separate training targets for base skill levels
    TAG_MINOR_SHOP_KEEPER_NAME,    // Seed shopkeeper names from all three keeper_name bytes
    TAG_MINOR_TERRAIN_CHANGE_POWER, // Marshall power in map_terrain_change_markers
    TAG_MINOR_TEMPORARY_WEAPONS,   // Implement the ability to give the player transient weapons
    TAG_MINOR_UNIQUE_ITEM_ID,      // Implement unique item IDs for better-handling transient weapons
    TAG_MINOR_FORM_XP_TRACKING,    // Tracking of how much XP per level was gained in each form
    TAG_MINOR_MONINFO_SPELLS,      // Marshall monster_info::spells
    TAG_MINOR_XOM_EXPLORATION,     // Add exploration tracking and effects to Xom
    TAG_MINOR_XOM_GUARDIANS,       // Add tracking for Xom's guardian blessing
    TAG_MINOR_SKILL_POINTS,        // Save the number of skill points available
    TAG_MINOR_FIX_BAD_SKILL_XP,    // Fix up games that had bad you.skill_exp_spent from a experience potion bug
    TAG_MINOR_XOM_BLESSING_BUMP,   // Bump the enum index of Xom blessings to make future edits easier
    TAG_MINOR_FIX_BAD_SKILL_XP_2,  // Fix up games where skill experience spent overflowed
#endif
    NUM_TAG_MINORS,
    TAG_MINOR_VERSION = NUM_TAG_MINORS - 1
};

// tags that affect loading bones files. If you do save compat that affects
// ghosts, these must be updated in addition to the enum above.
const set<int> bones_minor_tags =
        {TAG_MINOR_RESET,
#if TAG_MAJOR_VERSION == 34
         TAG_MINOR_NO_GHOST_SPELLCASTER,
         TAG_MINOR_MON_COLOUR_LOOKUP,
         TAG_MINOR_GHOST_ENERGY,
         TAG_MINOR_BOOL_FLIGHT,
         TAG_MINOR_POSITIONAL_MAGIC,
         TAG_MINOR_GHOST_MAGIC,
         TAG_MINOR_GHOST_UMBRAS,
         TAG_MINOR_GHOST_MOVE_SPEED_FIX,
         TAG_MINOR_GHOST_WILLPOWER,
         TAG_MINOR_GHOST_TITLE,
#endif
        };

#if TAG_MAJOR_VERSION == 34
// emergency sanity check -- keep minor tags from accidentally incrementing.
// See catch2 test_tag-version.cc for a more elaborated version of this.
COMPILE_CHECK(TAG_MINOR_GHOST_MAGIC == 213);
#endif

struct save_version
{
    save_version(int _major, int _minor) : major{_major}, minor{_minor}
    {
    }

    save_version() : save_version(-1,-1)
    {
    }

    static save_version current()
    {
        return save_version(TAG_MAJOR_VERSION, TAG_MINOR_VERSION);
    }

    static save_version current_bones()
    {
        return save_version(TAG_MAJOR_VERSION, *bones_minor_tags.crbegin());
    }

    static save_version minimum_supported()
    {
#if TAG_MAJOR_VERSION == 34
        return save_version(TAG_MAJOR_VERSION, TAG_MINOR_INVALID + 1);
#else
        return save_version(TAG_MAJOR_VERSION, 0);
#endif
    }

    bool valid() const
    {
        return major > 0 && minor > -1;
    }

    inline friend bool operator==(const save_version& lhs,
                                                    const save_version& rhs)
    {
        return lhs.major == rhs.major && lhs.minor == rhs.minor;
    }

    inline friend bool operator!=(const save_version& lhs,
                                                    const save_version& rhs)
    {
        return !operator==(lhs, rhs);
    }

    inline friend bool operator< (const save_version& lhs,
                                                    const save_version& rhs)
    {
        return lhs.major < rhs.major || lhs.major == rhs.major &&
                                                    lhs.minor < rhs.minor;
    }
    inline friend bool operator> (const save_version& lhs,
                                                    const save_version& rhs)
    {
        return  operator< (rhs, lhs);
    }
    inline friend bool operator<=(const save_version& lhs,
                                                    const save_version& rhs)
    {
        return !operator> (lhs, rhs);
    }
    inline friend bool operator>=(const save_version& lhs,
                                                    const save_version& rhs)
    {
        return !operator< (lhs,rhs);
    }


    bool is_future() const
    {
        return valid() && *this > save_version::current();
    }

    bool is_past() const
    {
        return valid() && *this < save_version::current();
    }

    bool is_ancient() const
    {
        return valid() && *this < minimum_supported();
    }

    bool is_compatible() const
    {
        return valid() && !is_ancient() && !is_future();
    }

    bool is_current() const
    {
        return valid() && *this == save_version::current();
    }

    bool is_bones_version() const
    {
        return valid() && is_compatible() && bones_minor_tags.count(minor) > 0;
    }

    int major;
    int minor;
};
