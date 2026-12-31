/**
 * @file
 * @brief Skill exercising functions.
**/

#include "AppHdr.h"

#include "skills.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sstream>

#include "ability.h"
#include "clua.h"
#include "chardump.h"
#include "describe-god.h"
#include "evoke.h"
#include "files.h"
#include "god-abil.h"
#include "god-conduct.h"
#include "god-passive.h"
#include "hints.h"
#include "item-prop.h"
#include "items.h"
#include "libutil.h"
#include "message.h"
#include "mutation.h"
#include "notes.h"
#include "options.h"
#include "output.h"
#include "random.h"
#include "religion.h"
#include "skill-menu.h"
#include "sprint.h"
#include "state.h"
#include "stringutil.h"
#include "tag-version.h"
#include "unwind.h"
#include "xom.h"

static int _train(skill_type exsk, int max_cost, bool simu = false);
static void _train_skills(const bool simu);
static int _training_target_skill_point_diff(skill_type exsk,
                                             int training_target, bool base);
static int _skill_points_for_target(skill_type exsk);

// Basic goals for titles:
// The higher titles must come last.
// Referring to the skill itself is fine ("Transmuter") but not impressive.
// No overlaps, high diversity.

// See the map "replacements" below for what @Genus@, @Adj@, etc. do.
// NOTE: Even though @foo@ could be used with most of these, remember that
// the character's race will be listed on the next line. It's only really
// intended for cases where things might be really awkward without it. -- bwr

// NOTE: If a skill name is changed, remember to also adapt the database entry.
static const char *skill_titles[NUM_SKILLS][7] =
{
  //  Skill name        levels 1-7       levels 8-14        levels 15-20       levels 21-26      level 27       skill abbr
    {"Fighting",       "Trooper",       "Fighter",         "Warrior",         "Slayer",         "Conqueror",    "Fgt"},
    {"Short Blades",   "Cutter",        "Slicer",          "Swashbuckler",    "Cutthroat",      "Politician",   "SBl"},
    {"Long Blades",    "Slasher",       "Carver",          "Fencer",          "@Adj@ Blade",    "Swordmaster",  "LBl"},
    {"Axes",           "Chopper",       "Cleaver",         "Severer",         "Executioner",    "Axe Maniac",   "Axs"},
    {"Maces & Flails", "Cudgeller",     "Basher",          "Bludgeoner",      "Shatterer",      "Skullcrusher", "M&F"},
    {"Polearms",       "Poker",         "Spear-Bearer",    "Impaler",         "Phalangite",     "@Adj@ Porcupine", "Pla"},
    {"Staves",         "Twirler",       "Cruncher",        "Stickfighter",    "Pulveriser",     "Chief of Staff", "Stv"},
#if TAG_MAJOR_VERSION == 34
    {"Slings",         "Vandal",        "Slinger",         "Whirler",         "Slingshot",      "@Adj@ Catapult", "Slg"},
#endif
    {"Ranged Weapons", "Shooter",       "Skirmisher",      "Marks@genus@",    "Crack Shot",     "Merry @Genus@",  "Rng"},
#if TAG_MAJOR_VERSION == 34
    {"Crossbows",      "Bolt Thrower",  "Quickloader",     "Sharpshooter",    "Sniper",         "@Adj@ Arbalest", "Crb"},
#endif
    {"Throwing",       "Chucker",       "Thrower",         "Deadly Accurate", "Hawkeye",        "@Adj@ Ballista", "Thr"},
    {"Armour",         "Covered",       "Protected",       "Tortoise",        "Impregnable",    "Invulnerable", "Arm"},
    {"Dodging",        "Ducker",        "Nimble",          "Spry",            "Acrobat",        "Intangible",   "Ddg"},
    {"Stealth",        "Sneak",         "Covert",          "Unseen",          "Imperceptible",  "Ninja",        "Sth"},
#if TAG_MAJOR_VERSION == 34
    {"Stabbing",       "Miscreant",     "Blackguard",      "Backstabber",     "Cutthroat",      "Politician",   "Stb"},
#endif
    {"Shields",        "Shield-Bearer", "Blocker",         "Peltast",         "Hoplite",        "@Adj@ Barricade", "Shd"},
#if TAG_MAJOR_VERSION == 34
    {"Traps",          "Scout",         "Disarmer",        "Vigilant",        "Perceptive",     "Dungeon Master", "Trp"},
#endif
    // STR based fighters, for DEX/martial arts titles see below. Felids get their own category, too.
    {"Unarmed Combat", "Ruffian",       "Grappler",        "Brawler",         "Wrestler",       "@Weight@weight Champion", "UC"},

    {"Spellcasting",   "Magician",      "Thaumaturge",     "Eclecticist",     "Sorcerer",       "Archmage",     "Spc"},
    {"Conjurations",   "Conjurer",      "Destroyer",       "Devastator",      "Ruinous",        "Annihilator",  "Conj"},
    {"Hexes",          "Vexing",        "Jinx",            "Bewitcher",       "Maledictor",     "Spellbinder",  "Hex"},
#if TAG_MAJOR_VERSION == 34
    {"Charms",         "Charmwright",   "Infuser",         "Anointer",        "Gracecrafter",   "Miracle Worker", "Chrm"},
#endif
    {"Summonings",     "Caller",        "Summoner",        "Convoker",        "Worldbinder",    "Planerender",  "Summ"},
    {"Necromancy",     "Grave Robber",  "Reanimator",      "Necromancer",     "Thanatomancer",  "@Genus_Short@ of Death", "Necr"},
    {"Translocations", "Grasshopper",   "Placeless @Genus@", "Blinker",       "Portalist",      "Plane @Walker@", "Tloc"},
    {"Forgecraft",     "Tinkerer",      "Fabricator",      "Mechanist",       "Siegecrafter",   "Architect of Ages", "Frge"},

    {"Fire Magic",     "Firebug",       "Arsonist",        "Scorcher",        "Pyromancer",     "Infernalist",  "Fire"},
    {"Ice Magic",      "Chiller",       "Frost Mage",      "Gelid",           "Cryomancer",     "Englaciator",  "Ice"},
    {"Air Magic",      "Gusty",         "Zephyrmancer",    "Stormcaller",     "Cloud Mage",     "Meteorologist", "Air"},
    {"Earth Magic",    "Digger",        "Geomancer",       "Earth Mage",      "Metallomancer",  "Petrodigitator", "Erth"},
    {"Alchemy",        "Apothecary",    "Toxicologist",    "Hermetic",        "Philosopher",    "Quintessent", "Alch"},

    // These titles apply to atheists only, worshippers of the various gods
    // use the god titles instead, depending on piety or, in Gozag's case, gold.
    // or, in U's case, invocations skill.
    {"Invocations",    "Unbeliever",    "Agnostic",        "Dissident",       "Heretic",        "Apostate",     "Invo"},
    {"Evocations",     "Charlatan",     "Prestidigitator", "Fetichist",       "Evocator",       "Ex Machina",  "Evo"},
    {"Shapeshifting",  "Changeling",    "Metamorph",       "Talismancer",     "Shapeless @Genus@",  "Protean", "Shft"},
};

static const char *martial_arts_titles[6] =
    {"Unarmed Combat", "Insei", "Martial Artist", "Black Belt", "Sensei", "Grand Master"};
static const char *claw_and_tooth_titles[6] =
    {"Unarmed Combat", "Scratcher", "Gouger", "Ripper", "Eviscerator", "Sabretooth"};

struct species_skill_aptitude
{
    species_type species;
    skill_type   skill;
    int aptitude;          // -50..50, with 0 for humans

    species_skill_aptitude(species_type _species,
                           skill_type _skill,
                           int _aptitude)
        : species(_species), skill(_skill), aptitude(_aptitude)
    {
    }
};

#include "aptitudes.h"

// Traditionally, Spellcasting and In/Evocations formed the exceptions here:
// Spellcasting skill was more expensive with about 130%, the other two got
// a discount with about 75%.
static int _spec_skills[NUM_SPECIES][NUM_SKILLS];

// The progress of skill_cost_level depends only on total experience points,
// it's independent of species. We try to keep close to the old system
// and use an experience aptitude of 130 as a reference (Tengu).
// This means that for a species with 130 exp apt, skill_cost_level should be
// the same as XL (unless the player has been drained).

// 130 exp apt is midway between +0 and -1 now. -- elliptic
unsigned int skill_cost_needed(int level)
{
    return exp_needed(level, 1) * 13;
}

static const int MAX_SKILL_COST_LEVEL = 27;

// skill_cost_level makes skills more expensive for more experienced characters
int calc_skill_cost(int skill_cost_level)
{
    const int cost[] = { 1, 2, 3, 4, 5,            // 1-5
                         7, 8, 9, 13, 22,         // 6-10
                         37, 48, 73, 98, 125,      // 11-15
                         145, 170, 190, 212, 225,  // 16-20
                         240, 255, 260, 265, 265,  // 21-25
                         265, 265 };
    COMPILE_CHECK(ARRAYSZ(cost) == MAX_SKILL_COST_LEVEL);

    ASSERT_RANGE(skill_cost_level, 1, MAX_SKILL_COST_LEVEL + 1);
    return cost[skill_cost_level - 1];
}

/**
 * The baseline skill cost for the 'cost' interface on the m screen.
 *
 * @returns the XP needed to go from level 0 to level 1 with +0 apt.
 */
int skill_cost_baseline()
{
    return skill_exp_needed(1, SK_FIGHTING, SP_HUMAN)
           - skill_exp_needed(0, SK_FIGHTING, SP_HUMAN);
}

/**
 * The skill cost to increase the given skill from its current level by one.
 *
 * @param sk the skill to check the player's level of
 * @returns the XP needed to increase from floor(level) to ceiling(level)
 */
int one_level_cost(skill_type sk)
{
    if (you.skills[sk] >= MAX_SKILL_LEVEL)
        return 0;
    return skill_exp_needed(you.skills[sk] + 1, sk)
           - skill_exp_needed(you.skills[sk], sk);
}

/**
 * The number displayed in the 'cost' interface on the m screen.
 *
 * @param sk the skill to compute the cost of
 * @returns the cost of raising sk from floor(level) to ceiling(level),
 *          as a multiple of skill_cost_baseline()
 */
float scaled_skill_cost(skill_type sk)
{
    if (you.skills[sk] == MAX_SKILL_LEVEL || is_useless_skill(sk, false))
        return 0;
    int baseline = skill_cost_baseline();
    int next_level = one_level_cost(sk);
    if (you.skill_manual_points[sk])
        baseline *= 2;

    return (float)next_level / baseline;
}

/// Ensure that all magic skills are at the same level, e.g. at game start or for save compat.
void cleanup_innate_magic_skills()
{
    unsigned int magic_xp = 0;
    unsigned int n_skills = 0;
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; sk++)
    {
        if (is_useless_skill(sk, false))
            continue;
        magic_xp += you.skill_points[sk];
        ++n_skills;
    }
    // Lossy, sorry.
    const unsigned int xp_per = magic_xp / n_skills;

    int lvl = 0;
    while (xp_per > skill_exp_needed(lvl + 1, SK_SPELLCASTING))
        ++lvl;

    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; sk++)
    {
        if (is_useless_skill(sk, false))
            continue;
        you.skill_points[sk] = xp_per;
        you.skills[sk] = lvl;
    }
}

// Characters are actually granted skill points, not skill levels.
// Here we take racial aptitudes into account in determining final
// skill levels.
void reassess_starting_skills(bool balance_djinn)
{
    // go backwards, need to do Dodging before Armour
    // "sk >= SK_FIRST_SKILL" might be optimised away, so do this differently.
    for (skill_type next = NUM_SKILLS; next > SK_FIRST_SKILL; )
    {
        skill_type sk = --next;
        ASSERT(you.skills[sk] == 0 || !is_useless_skill(sk, false));

        // Grant the amount of skill points required for a human.
        you.skill_points[sk] = you.skills[sk] ?
            skill_exp_needed(you.skills[sk], sk, SP_HUMAN) + 1 : 0;

        item_def* current_armour = you.body_armour();

        // No one who can't wear mundane heavy armour should start with
        // the Armour skill -- D:1 dragon armour is too unlikely.
        // However, specifically except the special case of Sp/Tr/On
        // wanderers starting with acid dragon scales.
        if (sk == SK_DODGING && you.skills[SK_ARMOUR]
            && (is_useless_skill(SK_ARMOUR)
                || you_can_wear(SLOT_BODY_ARMOUR) != true)
            && !(current_armour
                 && current_armour->sub_type == ARM_ACID_DRAGON_ARMOUR))
        {
            you.skill_points[sk] += skill_exp_needed(you.skills[SK_ARMOUR],
                SK_ARMOUR, SP_HUMAN) + 1;
            you.skills[SK_ARMOUR] = 0;
        }

        if (!you.skill_points[sk])
            continue;

        // convert a percentage of gnoll skill points to a manual
        if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        {
            int holdover = you.skill_points[sk] / 2;
            you.skill_points[sk] -= holdover;
            ASSERT(you.skill_points[sk] >= 0);
            you.skill_manual_points[sk] = holdover;
        }

        // Find out what level that earns this character.
        you.skills[sk] = 0;

        for (int lvl = 1; lvl <= 8; ++lvl)
        {
            if (you.skill_points[sk] > skill_exp_needed(lvl, sk))
                you.skills[sk] = lvl;
            else
                break;
        }

        // Wanderers get at least 1 level in their skills.
        if (you.char_class == JOB_WANDERER && you.skills[sk] < 1)
        {
            you.skill_points[sk] = skill_exp_needed(1, sk);
            you.skills[sk] = 1;
        }

        // Spellcasters should always have Spellcasting skill.
        if (sk == SK_SPELLCASTING && you.skills[sk] < 1)
        {
            you.skill_points[sk] = skill_exp_needed(1, sk);
            you.skills[sk] = 1;
        }
    }

    // For a new game, this is called after training is calculated.
    if (balance_djinn && you.has_mutation(MUT_INNATE_CASTER))
        cleanup_innate_magic_skills();
}

static void _change_skill_level(skill_type exsk, int n)
{
    ASSERT(n != 0);
    bool need_reset = false;

    you.skills[exsk] = max(0, you.skills[exsk] + n);

    take_note(Note(n > 0 ? NOTE_GAIN_SKILL : NOTE_LOSE_SKILL,
                   exsk, you.skills[exsk]));

    // are you drained/crosstrained/ash'd in the relevant skill?
    const bool specify_base = you.skill(exsk, 1) != you.skill(exsk, 1, true);
    if (you.skills[exsk] == MAX_SKILL_LEVEL)
        mprf(MSGCH_INTRINSIC_GAIN, "You have mastered %s!", skill_name(exsk));
    else if (abs(n) == 1 && you.num_turns)
    {
        mprf(MSGCH_INTRINSIC_GAIN, "Your %s%s skill %s to level %d!",
             specify_base ? "base " : "",
             skill_name(exsk), (n > 0) ? "increases" : "decreases",
             you.skills[exsk]);
    }
    else if (you.num_turns)
    {
        mprf(MSGCH_INTRINSIC_GAIN, "Your %s%s skill %s %d levels and is now "
             "at level %d!",
             specify_base ? "base " : "",
             skill_name(exsk),
             (n > 0) ? "gained" : "lost",
             abs(n), you.skills[exsk]);
    }

    if (you.skills[exsk] == n && n > 0)
        hints_gained_new_skill(exsk);

    if (n > 0 && you.num_turns)
        learned_something_new(HINT_SKILL_RAISE);

    if (you.skills[exsk] - n == MAX_SKILL_LEVEL)
    {
        you.train[exsk] = TRAINING_ENABLED;
        need_reset = true;
    }

    if (exsk == SK_SPELLCASTING && you.skills[exsk] == n && n > 0)
        learned_something_new(HINT_GAINED_SPELLCASTING);

    if (need_reset)
        reset_training();

    // calc_hp() has to be called here because it currently doesn't work
    // right if you.skills[] hasn't been updated yet.
    if (exsk == SK_FIGHTING || exsk == SK_SHAPESHIFTING)
        calc_hp(true);
}

// Called whenever a skill is trained.
void redraw_skill(skill_type exsk, skill_type old_best_skill, bool recalculate_order)
{
    const bool trained_form = exsk == SK_SHAPESHIFTING && you.form != transformation::none;
    if (exsk == SK_FIGHTING || trained_form)
        calc_hp(true);

    if (exsk == SK_INVOCATIONS || exsk == SK_SPELLCASTING
        || exsk == SK_SHAPESHIFTING && you.form == transformation::walking_scroll)
    {
        calc_mp();
    }

    if (exsk == SK_DODGING || exsk == SK_ARMOUR || trained_form)
        you.redraw_evasion = true;

    if (exsk == SK_ARMOUR || exsk == SK_SHIELDS || exsk == SK_ICE_MAGIC
        || exsk == SK_EARTH_MAGIC || trained_form)
    {
        you.redraw_armour_class = true;
    }

    if (recalculate_order)
    {
        // Recalculate this skill's order for tie breaking skills
        // at its new level.   See skills.cc::init_skill_order()
        // for more details.  -- bwr
        you.skill_order[exsk] = 0;
        for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
        {
            if (sk != exsk && you.skill(sk, 10, true) >= you.skill(exsk, 10, true))
                you.skill_order[exsk]++;
        }

        const skill_type best = best_skill(SK_FIRST_SKILL, SK_LAST_SKILL);
        if (best != old_best_skill || old_best_skill == exsk)
        {
            you.redraw_title = true;
            // The player symbol depends on best skill title.
            update_player_symbol();
        }
    }
}

int calc_skill_level_change(skill_type sk, int starting_level, int sk_points)
{
    int new_level = starting_level;
    while (1)
    {
        if (new_level < MAX_SKILL_LEVEL
            && sk_points >= (int) skill_exp_needed(new_level + 1, sk))
        {
            ++new_level;
        }
        else if (sk_points < (int) skill_exp_needed(new_level, sk))
        {
            new_level--;
            ASSERT(new_level >= 0);
        }
        else
            break;
    }
    return new_level;
}

void check_skill_level_change(skill_type sk, bool do_level_up)
{
    const int new_level = calc_skill_level_change(sk, you.skills[sk], you.skill_points[sk]);

    if (new_level != you.skills[sk])
    {
        if (do_level_up)
            _change_skill_level(sk, new_level - you.skills[sk]);
        else
            you.skills[sk] = new_level;
    }
}

// Fill a queue in random order with the values of the array.
template <typename T, int SIZE>
static void _init_queue(list<skill_type> &queue, FixedVector<T, SIZE> &array)
{
    ASSERT(queue.empty());

    while (1)
    {
        skill_type sk = (skill_type)random_choose_weighted(array);
        if (is_invalid_skill(sk))
            break;
        queue.push_back(sk);
        --array[sk];
    }

    ASSERT(queue.size() == (unsigned)EXERCISE_QUEUE_SIZE);
}

string skill_names(const skill_set &skills)
{
    return comma_separated_fn(begin(skills), end(skills), skill_name);
}

/// Do we show this skill regardless of equipment, abilities and spells?
static bool _skill_always_shown(skill_type sk)
{
    if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        return true;

    switch (sk)
    {
    case SK_FIGHTING:
    case SK_ARMOUR:
    case SK_DODGING:
    case SK_STEALTH:
    case SK_UNARMED_COMBAT:
    case SK_SPELLCASTING:
        return !is_useless_skill(sk);
    default:
        return false;
    }
}

/**
 * Which skills should be shown in the skill menu when not showing all skills?
 *
 * This is the set of skills which are worth showing by default, examining the
 * player's inventory, spells and god abilities to see which skills are useful.
 */
skill_set default_shown_skills()
{
    skill_set shown;

    // Skills that we show by default or have a manual for
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
        if (_skill_always_shown(sk) || you.skill_manual_points[sk])
            shown.insert(sk);

    // Skills for items
    for (const auto &item : you.inv)
        if (item.defined())
            item_skills(item, shown);

    // Skills for spells
    for (spell_type spell : you.spells)
        if (spell != SPELL_NO_SPELL)
            spell_skills(spell, shown);

    // Skills for gods
    for (ability_type abil : get_god_abilities())
        shown.insert(abil_skill(abil));

    // Skills we are training or have experience in
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
        if (you.training[sk] || you.skill(sk, 10, false, false))
            shown.insert(sk);

    // Drop any invalid or useless skills
    for (auto it = shown.begin(); it != shown.end(); )
    {
        if (is_invalid_skill(*it) || is_useless_skill(*it))
            it = shown.erase(it);
        else
            ++it;
    }

    // Djinn show all of their magic skills if any one of them is shown.
    if (you.has_mutation(MUT_INNATE_CASTER)
        && any_of(begin(shown), end(shown), is_magic_skill))
    {
        for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
            if (!is_useless_skill(sk))
                shown.insert(sk);
    }

    return shown;
}

void init_train()
{
    for (int i = 0; i < NUM_SKILLS; ++i)
    {
        if (!is_useless_skill((skill_type) i) && you.skill_points[i])
            you.train[i] = you.train_alt[i] = TRAINING_ENABLED;
        else
        {
            const bool gnoll_enable = you.has_mutation(MUT_DISTRIBUTED_TRAINING)
                                        && !is_removed_skill((skill_type) i);
            // Skills are on by default in auto mode and off in manual.
            you.train[i] = (training_status) (gnoll_enable
                                                || you.auto_training);
            you.train_alt[i] =
                (training_status) (gnoll_enable || !you.auto_training);
        }
    }

    // We reassign skill points at the end of skill init in order to get
    // training right, so need to turn these on manually.
    if (you.has_mutation(MUT_INNATE_CASTER))
    {
        for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
        {
            if (!is_useless_skill(sk) && you.skill_points[sk])
            {
                set_magic_training(TRAINING_ENABLED);
                break;
            }
        }
    }
}

static bool _cmp_rest(const pair<skill_type, int64_t>& a,
                      const pair<skill_type, int64_t>& b)
{
    return a.second < b.second;
}

/**
 * Scale an array.
 *
 * @param array The array to be scaled.
 * @param scale The new scale of the array.
 * @param exact When true, make sure that the sum of the array elements
 *              is equal to the scale.
 */
template <typename T, int SIZE>
static void _scale_array(FixedVector<T, SIZE> &array, int scale, bool exact)
{
    int64_t total = 0;
    // First, we calculate the sum of the values to be scaled.
    for (int i = 0; i < NUM_SKILLS; ++i)
        total += array[i];

    vector<pair<skill_type, int64_t> > rests;
    int scaled_total = 0;

    // All skills disabled, nothing to do.
    if (!total)
        return;

    // Now we scale the values.
    for (int i = 0; i < NUM_SKILLS; ++i)
        if (array[i] > 0)
        {
            int64_t result = (int64_t)array[i] * (int64_t)scale;
            const int64_t rest = result % total;
            if (rest)
                rests.emplace_back(skill_type(i), rest);
            array[i] = (int)(result / total);
            scaled_total += array[i];
        }

    ASSERT(scaled_total <= scale);

    if (!exact || scaled_total == scale)
        return;

    // We ensure that the percentage always add up to 100 by increasing the
    // training for skills which had the higher rest from the above scaling.
    sort(rests.begin(), rests.end(), _cmp_rest);
    for (auto &rest : rests)
    {
        if (scaled_total >= scale)
            break;

        ++array[rest.first];
        ++scaled_total;
    }

    ASSERT(scaled_total == scale);
}

int calc_skill_cost_level(int xp, int start)
{
    while (start < MAX_SKILL_COST_LEVEL
           && xp >= (int) skill_cost_needed(start + 1))
    {
        ++start;
    }
    while (start > 0
           && xp < (int) skill_cost_needed(start))
    {
        --start;
    }
    return start;
}

/*
 * Init the training array by scaling down the skill_points array to 100.
 * Used at game setup, when upgrading saves and when loading dump files.
 */
void init_training()
{
    FixedVector<unsigned int, NUM_SKILLS> skills;
    skills.init(0);
    for (int i = 0; i < NUM_SKILLS; ++i)
        if (skill_trained(i))
            skills[i] = sqr(you.skill_points[i]);

    _scale_array(skills, EXERCISE_QUEUE_SIZE, true);
    _init_queue(you.exercises, skills);

    for (int i = 0; i < NUM_SKILLS; ++i)
        skills[i] = sqr(you.skill_points[i]);

    _scale_array(skills, EXERCISE_QUEUE_SIZE, true);
    _init_queue(you.exercises_all, skills);

    reset_training();
}

bool skills_being_trained()
{
    for (int i = 0; i < NUM_SKILLS; ++i)
    {
        skill_type sk = static_cast<skill_type>(i);
        if (skill_trained(sk))
            return true;
    }
    return false;
}

// Make sure at least one skill is selected.
// If not, go to the skill menu and return true.
bool check_selected_skills()
{
    if (you.should_retrain)
        you.should_retrain = false;
    else if (skills_being_trained())
        return false;

    if (!trainable_skills())
    {
        if (!you.received_noskill_warning)
        {
            you.received_noskill_warning = true;
            mpr("You cannot train any new skills!");
        }
        // It's possible to have no selectable skills, if they are all
        // untrainable or level 27, so we don't assert.
        return false;
    }

    // Calling a user lua function here to allow enabling skills without user
    // prompt (much like the callback auto_experience for the case of potion of
    // experience).
    if (clua.callbooleanfn(false, "skill_training_needed", nullptr))
    {
        // did the callback do anything?
        if (skills_being_trained())
            return true;
    }

    if (crawl_state.seen_hups)
    {
        save_game(true, "Game saved, see you later!");
        return false;
    }

    mpr("You need to enable at least one skill for training.");
    // Training will be fixed up on load if this ASSERT triggers.
    ASSERT(!you.has_mutation(MUT_DISTRIBUTED_TRAINING));
    more();
    reset_training();
    skill_menu();
    redraw_screen();
    update_screen();
    return true;
}

static bool _unmaxed_skill(skill_type sk)
{
    return !is_removed_skill(sk) && you.skills[sk] < MAX_SKILL_LEVEL;
}

static int _num_unmaxed_magic_skills()
{
    int n_skills = 0;
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
        if (_unmaxed_skill(sk))
            n_skills++;
    return n_skills;
}

/// Set all magic skills to the same training value.
static void _balance_magic_training()
{
    // To minimize int rounding issues with manual training,
    // scale up skill training numbers here. We'll scale em back down later.
    for (int i = 0; i < NUM_SKILLS; ++i)
        you.training[i] *= 100;

    const int n_skills = _num_unmaxed_magic_skills();
    int train_total = 0;
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
    {
        if (!_unmaxed_skill(sk))
        {
            you.training[sk] = 0;
            continue;
        }
        train_total += you.training[sk];
    }
    if (!train_total)
        return;

    ASSERT(n_skills > 0);
    // Total training for all magic skills should be the base average,
    // divided between each skill.
    const int to_train = max(train_total / (n_skills * n_skills), 1);
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
        if (_unmaxed_skill(sk))
            you.training[sk] = to_train;
}

/**
 * Reset the training array. Disabled skills are skipped.
 * In automatic mode, we use values from the exercise queue.
 * In manual mode, all enabled skills are set to the same value.
 * Result is scaled back to 100.
 */
void reset_training()
{
    // Disable this here since we don't want any autotraining related skilling
    // changes for Gnolls.
    if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        you.auto_training = false;

    // We clear the values in the training array. In auto mode they are set
    // to 0 (and filled later with the content of the queue), in manual mode,
    // the trainable ones are set to 1 (or 2 for focus).
    for (int i = 0; i < NUM_SKILLS; ++i)
    {
        // skill_trained doesn't work for gnolls, but all existent skills
        // will be set as enabled here.
        if (!you.has_mutation(MUT_DISTRIBUTED_TRAINING)
            && (you.auto_training || !skill_trained(i)))
        {
            you.training[i] = 0;
        }
        else
            you.training[i] = you.train[i];
    }

    bool empty = true;
    // In automatic mode, we fill the array with the content of the queue.
    if (you.auto_training)
    {
        for (auto sk : you.exercises)
        {
            if (skill_trained(sk))
            {
                you.training[sk] += you.train[sk];
                empty = false;
            }
        }

        // We count the practise events in the other queue.
        FixedVector<unsigned int, NUM_SKILLS> exer_all;
        exer_all.init(0);
        for (auto sk : you.exercises_all)
        {
            if (skill_trained(sk))
            {
                exer_all[sk] += you.train[sk];
                empty = false;
            }
        }

        // We keep the highest of the 2 numbers.
        for (int sk = 0; sk < NUM_SKILLS; ++sk)
            you.training[sk] = max(you.training[sk], exer_all[sk]);

        // Adjust up training so that djinni train magic skills at roughly the
        // same rate as normal casters.
        if (you.has_mutation(MUT_INNATE_CASTER))
        {
            const int n_skills = _num_unmaxed_magic_skills();
            for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
                you.training[sk] *= n_skills;
        }

        // The selected skills have not been exercised recently. Give them all
        // a default weight of 1 (or 2 for focus skills).
        if (empty)
        {
            for (int sk = 0; sk < NUM_SKILLS; ++sk)
                if (skill_trained(sk))
                    you.training[sk] = you.train[sk];
        }

        // Focused skills get at least 20% training.
        for (int sk = 0; sk < NUM_SKILLS; ++sk)
            if (you.train[sk] == 2 && you.training[sk] < 20
                && !is_useless_skill((skill_type) sk))
            {
                you.training[sk] += 5 * (5 - you.training[sk] / 4);
            }
    }

    if (you.has_mutation(MUT_INNATE_CASTER))
        _balance_magic_training();

    _scale_array(you.training, 100, !you.has_mutation(MUT_INNATE_CASTER));
    if (you.has_mutation(MUT_DISTRIBUTED_TRAINING)
        || you.has_mutation(MUT_INNATE_CASTER))
    {
        // we use the full set of skills to calculate gnoll/dj percentages,
        // but they don't actually get to train sacrificed skills.
        for (int i = 0; i < NUM_SKILLS; ++i)
            if (is_useless_skill((skill_type) i))
                you.training[i] = 0;
    }
}

void exercise(skill_type exsk, int deg)
{
    if (you.skills[exsk] >= MAX_SKILL_LEVEL)
        return;

    dprf(DIAG_SKILLS, "Exercise %s by %d.", skill_name(exsk), deg);

    // push first in case queues are empty, like during -test
    while (deg > 0)
    {
        if (skill_trained(exsk))
        {
            you.exercises.push_back(exsk);
            you.exercises.pop_front();
        }
        you.exercises_all.push_back(exsk);
        you.exercises_all.pop_front();
        deg--;
    }
    reset_training();
}

// Check if we should stop training this skill immediately.
// We look at skill points because actual level up comes later.
static bool _level_up_check(skill_type sk, bool simu)
{
    // Don't train past level 27.
    if (you.skill_points[sk] >= skill_exp_needed(MAX_SKILL_LEVEL, sk))
    {
        you.training[sk] = 0;
        if (!simu)
        {
            you.train[sk] = TRAINING_DISABLED;
            you.train_alt[sk] = TRAINING_DISABLED;
        }
        return true;
    }

    return false;
}

bool is_mundane_skill(skill_type sk)
{
    return sk <= SK_LAST_MUNDANE;
}

bool is_magic_skill(skill_type sk)
{
    return sk > SK_LAST_MUNDANE && sk <= SK_LAST_MAGIC;
}

pair<int, int> _gnoll_total_skill_cost();

static int _magic_training()
{
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
        if (you.training[sk])
            return you.training[sk];
    return 0;
}

static const int NO_TRAINING = 10000;

/// What is the skill you are currently training at the lowest non-zero percent?
static unsigned int _min_training_level()
{
    unsigned int min = NO_TRAINING;
    for (skill_type i = SK_FIRST_SKILL; i < NUM_SKILLS; ++i)
        if (you.training[i] && you.training[i] < min)
            min = you.training[i];
    return min;
}

static bool _is_sacrificed_skill(skill_type skill);

/// If you want to raise each currently-trained skill by an amount
/// proportionate to their training %s, how many points do you need total?
static int _min_points_to_raise_all(int min_training)
{
    int points = 0;
    for (skill_type i = SK_FIRST_SKILL; i < NUM_SKILLS; ++i)
        if (you.training[i])
            points += you.training[i] / min_training;

    // If the player sacrificed a magic skill, if we're training any magic,
    // waste skill point(s) on that skill.
    const int magic_training = _magic_training();
    if (magic_training)
        for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
            if (_is_sacrificed_skill(sk))
                points += magic_training / min_training;

    return points;
}

static int _innate_casting_magic_max_spend_for_target()
{
    int max_training = INT_MAX;
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
    {
        if (!you.training[sk])
            continue;

        max_training = min(max_training, _skill_points_for_target(sk));
    }
    return max_training;
}

/**
 * Train Djinn skills such that the same amount of experience is put into all
 * spellcasting skills. This means that we need to make sure we have enough
 * xp to level *all* selected skills proportionate to you.training before we put
 * xp into *any* skill.
 */
static void _train_with_innate_casting(bool simu)
{
    while (true) {
        const int min = _min_training_level();
        if (min == NO_TRAINING) // no skills set to train
            return;

        const int points = _min_points_to_raise_all(min);
        if (you.skill_points_available < points)
            break;

        const int max_magic_skill_spend =
                                  _innate_casting_magic_max_spend_for_target();

        // OK, we should be able to train everything.
        for (int i = 0; i < NUM_SKILLS; ++i)
        {
            if (!you.training[i])
                continue;
            int p = you.training[i] / min;
            if (is_magic_skill((skill_type)i) && p > max_magic_skill_spend)
                p = max_magic_skill_spend;
            // We don't want to disable training for magic skills midway.
            // Finish training all skills and check targets afterward.
            const auto sk = static_cast<skill_type>(i);
            _train(sk, p, simu);
            _level_up_check(sk, simu);
        }

        // If the player sacrificed a magic skill, if we're training any magic,
        // waste skill point(s) on that skill.
        const int magic_training = _magic_training();
        if (magic_training)
        {
            for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
            {
                if (!_is_sacrificed_skill(sk))
                    continue;
                int p = magic_training / min;
                if (p > max_magic_skill_spend)
                    p = max_magic_skill_spend;
                you.skill_points_available -= p;
                ASSERT(you.skill_points_available >= 0);
            }
        }

        check_training_targets();
    }
}

static void _train_distributed_skills(bool simu)
{
    // We only train one skill point at a time into each skill because skills
    // hitting max can change the training cost
    while (true)
    {
        const pair<int, int> cost = _gnoll_total_skill_cost();
        if (cost.first <= 0)
            break;
        const int max_cost = div_round_up(cost.first, cost.second);
        if (you.skill_points_available < max_cost)
            break;

        int actual_cost = div_rand_round(cost.first, cost.second);
        int old_sp_available = you.skill_points_available;
        for (int i = NUM_SKILLS - 1; i >= 0; --i)
        {
            if (you.training[i] <= 0)
                continue;
            skill_type sk = static_cast<skill_type>(i);
            _train(sk, 1, simu);
            _level_up_check(sk, simu);
        }
        you.skill_points_available = old_sp_available - actual_cost;
        ASSERT(you.skill_points_available >= 0);
        dprf(DIAG_SKILLS,
            "Trained all gnoll skills by 1 at total cost %d.", actual_cost);
    }
}

void train_skills(bool simu)
{
    if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        _train_distributed_skills(simu);
    else if (you.has_mutation(MUT_INNATE_CASTER))
        _train_with_innate_casting(simu);
    else
        _train_skills(simu);

    for (int i = 0; i < NUM_SKILLS; ++i)
        check_skill_level_change(static_cast<skill_type>(i), !simu);

    // We might have disabled some skills on level up.
    reset_training();

    // Check if we need to update a gale centaur's prevailing wind.
    update_four_winds();
}

static void _train_skills(const bool simu)
{
    // The number of skill points we would like to put into each skill scaled
    // by total_training to make it an integer
    FixedVector<int, NUM_SKILLS> skill_weights;
    vector<skill_type> skill_order;
#ifdef DEBUG_DIAGNOSTICS
    FixedVector<int, NUM_SKILLS> total_gain;
    total_gain.init(0);
#endif

    // pre-check training targets -- may disable some skills.
    if (!simu)
        check_training_targets();

    while (you.skill_points_available > 0)
    {
        const int old_sp_available = you.skill_points_available;
        skill_weights.init(0);
        skill_order.clear();

        int total_training = 0;
        for (int i = 0; i < NUM_SKILLS; ++i)
        {
            if (you.training[i] <= 0)
                continue;
            skill_weights[i] = you.training[i] * you.skill_points_available;
            total_training += you.training[i];
            skill_order.push_back(static_cast<skill_type>(i));
        }

        // The order we increase skills in can affect what title the player gets
        // and how much we exceed targets due to cross training, so process the
        // skills in a random order.
        shuffle_array(skill_order);

        for (skill_type sk : skill_order)
        {
            if (skill_weights[sk] < total_training)
                continue;
            int sp_to_spend = skill_weights[sk] / total_training;
            skill_weights[sk] -= sp_to_spend * total_training;
            int gain = _train(sk, sp_to_spend, simu);
            if (_level_up_check(sk, simu))
                skill_weights[sk] = 0;
#ifdef DEBUG_DIAGNOSTICS
            total_gain[sk] += gain;
#else
            UNUSED(gain);
#endif
        }

        // If there are still skill points available, we use them to train
        // skills selected with random_choose_weighted
        while (you.skill_points_available > 0)
        {
            skill_type sk = SK_NONE;
            sk = static_cast<skill_type>(random_choose_weighted(skill_weights));
            if (is_invalid_skill(sk))
                break;
            int gain = _train(sk, 1, simu);
            skill_weights[sk] = 0;
            _level_up_check(sk, simu);
#ifdef DEBUG_DIAGNOSTICS
            total_gain[sk] += gain;
#else
            UNUSED(gain);
#endif
        }

        if (!simu)
            check_training_targets();

        // No skill to train. Can happen if all skills are at 27.
        if (old_sp_available == you.skill_points_available)
            break;
    }

#ifdef DEBUG_DIAGNOSTICS
    if (!crawl_state.script)
    {
        for (int i = 0; i < NUM_SKILLS; ++i)
        {
            skill_type sk = static_cast<skill_type>(i);
            if (total_gain[sk] && !simu
                && !you.has_mutation(MUT_DISTRIBUTED_TRAINING))
            {
                dprf(DIAG_SKILLS, "Trained %s by %d.",
                     skill_name(sk), total_gain[sk]);
            }
        }
    }
#endif
}

bool skill_trained(int i)
{
    return !is_useless_skill((skill_type) i) && you.train[i];
}

/**
 * Is the given training target met or exceeded for skill sk?
 *
 * @param sk the skill to check.
 * @param target the target to check against.
 * @param base whether to check the base skill level, rather than the modified
 * one. The modified level checks crosstraining and ash bonuses, but not other
 * skill modifiers.
 *
 * @return whether the skill target has been met.
 */
bool target_met(skill_type sk, unsigned int target, bool base)
{
    return you.skill(sk, 10, base, false) >= (int) target;
}

/**
 * Is the training target of the given kind, if any, met or exceeded for skill
 * sk?
 *
 * @param sk the skill to check.
 * @param base whether to check the base target, rather than the modified one.
 *
 * @return whether the skill target has been met.
 */
bool target_met(skill_type sk, bool base)
{
    return target_met(sk, you.get_training_target(sk, base), base);
}

static bool _check_training_target(skill_type sk, bool base)
{
    auto &targets = base ? you.base_training_targets : you.training_targets;
    if (targets[sk] && target_met(sk, base))
    {
        auto targ = targets[sk];
        targets[sk] = 0;
        if (you.has_mutation(MUT_INNATE_CASTER) && is_magic_skill(sk))
            set_magic_training(TRAINING_DISABLED);
        else
            you.train_alt[sk] = you.train[sk] = TRAINING_DISABLED;
        mprf("%sraining target %d.%d for %s reached!",
            base ? "Base t" : "T", targ / 10, targ % 10, skill_name(sk));
        return true;
    }
    return false;
}

/**
 * Check the training targets (if any) for skill sk, and change state
 * appropriately. If a target has been met or exceeded, this will turn off
 * that target for that skill, and stop training it. This does *not* reset the
 * training percentages, though, so if it's used mid-training, you need to take
 * care of that.
 *
 * @param sk the skill to check.
 * @return whether a target was reached.
 */
bool check_training_target(skill_type sk)
{
    bool change = _check_training_target(sk, false);
    change |= _check_training_target(sk, true);
    return change;
}

/**
 * Check the training target (if any) for all skills, and change state
 * appropriately.
 *
 * @return whether any target was reached.
 *
 * @see check_training_target
 */
bool check_training_targets()
{
    bool change = false;
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
        change |= check_training_target(sk);
    if (change)
        reset_training();
    return change;
}

//#define DEBUG_TRAINING_COST
void check_skill_cost_change(bool quiet)
{
#ifdef DEBUG_TRAINING_COST
    int initial_cost = you.skill_cost_level;
#endif

    you.skill_cost_level = calc_skill_cost_level(you.skill_exp_spent,
                                                 you.skill_cost_level);

#ifdef DEBUG_TRAINING_COST
    if (!quiet && initial_cost != you.skill_cost_level)
        dprf("Adjusting skill cost level to %d", you.skill_cost_level);
#else
    UNUSED(quiet);
#endif
}

void gain_skill_experience(int amount)
{
    // Stop gaining skill experience when we have gained ridiculous amounts
    // to prevent you.skill_exp_spent from overflowing
    constexpr int max_skill_experience = 2000000000;
    int max_gain = max(max_skill_experience - you.skill_exp_spent, 0);
    amount = min(amount, max_gain);

    you.skill_exp_available += amount;
#ifdef DEBUG_TRAINING_COST
    int total_sp_gained = 0;
    int total_skill_xp_cost = 0;
#endif
    while (true)
    {
        int skill_point_cost = calc_skill_cost(you.skill_cost_level);
        if (you.skill_exp_available < skill_point_cost)
            break;
        int sp_gain = you.skill_exp_available / skill_point_cost;
        if (you.skill_cost_level < MAX_SKILL_COST_LEVEL)
        {
            int next_level_start = skill_cost_needed(you.skill_cost_level + 1);
            int skill_xp_on_level = next_level_start - you.skill_exp_spent;
            int max_sp_gain = div_round_up(skill_xp_on_level, skill_point_cost);
            sp_gain = min(sp_gain, max_sp_gain);
        }
        int skill_xp_cost = sp_gain * skill_point_cost;
        you.skill_points_available += sp_gain;
        you.skill_exp_available -= skill_xp_cost;
        you.skill_exp_spent += skill_xp_cost;
        check_skill_cost_change();
#ifdef DEBUG_TRAINING_COST
        total_sp_gained += sp_gain;
        total_skill_xp_cost += skill_xp_cost;
#endif
    }
#ifdef DEBUG_TRAINING_COST
        dprf(DIAG_SKILLS, "Total skill points gained: %d, cost: %d skill XP.",
             total_sp_gained, total_skill_xp_cost);
#endif
}

static int _useless_skill_count()
{
    int count = 0;
    for (skill_type skill = SK_FIRST_SKILL; skill < NUM_SKILLS; ++skill)
    {
        if (is_removed_skill(skill))
            continue;
        if (is_useless_skill(skill))
            count++;
    }
    return count;
}

static int _total_skill_count()
{
    int count = 0;
    for (skill_type skill = SK_FIRST_SKILL; skill < NUM_SKILLS; ++skill)
    {
        if (is_removed_skill(skill))
            continue;
        count++;
    }
    return count;
}

static int _trained_skill_count()
{
    int result = 0;
    for (int i = 0; i < NUM_SKILLS; ++i)
    {
        if (you.training[i] > 0)
            result++;
    }
    return result;
}

// The current cost of raising each skill by one skill point, taking the
// gnoll penalty for useless skills into account. Used to ensure that gnoll
// skills rise evenly - we don't train anything unless we have this many skill
// points to spend.
pair<int, int> _gnoll_total_skill_cost()
{
    const int useless_count = _useless_skill_count();
    const int total_count = _total_skill_count();
    const int trained_count = _trained_skill_count();
    const int denom = total_count - useless_count;
    if (denom <= 0)
        return { 0, 1 };
    return { total_count * trained_count, denom };
}

int gnoll_total_skill_cost()
{
    pair<int, int> result = _gnoll_total_skill_cost();
    return div_round_up(result.first, result.second);
}

// The current skill point cost of raising all djinni magic skills by one point
int djinni_magic_skill_cost()
{
    int result = 0;
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
    {
        if (can_enable_skill(sk) || _is_sacrificed_skill(sk))
            result++;
    }
    return result;
}

void change_skill_points(skill_type sk, int points, bool do_level_up)
{
    if (static_cast<int>(you.skill_points[sk]) < -points)
        points = -(int)you.skill_points[sk];

    you.skill_points[sk] += points;

    check_skill_level_change(sk, do_level_up);
}

enum wind_skill_type
{
    WIND_MELEE,
    WIND_RANGED,
    WIND_STEALTH,
    WIND_MAGIC,

    WIND_NONE = -1
};

static wind_skill_type _skill_to_wind(skill_type sk)
{
    switch (sk)
    {
        case SK_LONG_BLADES:
        case SK_UNARMED_COMBAT:
        case SK_MACES_FLAILS:
        case SK_AXES:
        case SK_STAVES:
        case SK_POLEARMS:
            return WIND_MELEE;

        case SK_RANGED_WEAPONS:
            return WIND_RANGED;

        case SK_SHORT_BLADES:
        case SK_STEALTH:
            return WIND_STEALTH;

        case SK_AIR_MAGIC:
        case SK_EARTH_MAGIC:
        case SK_FIRE_MAGIC:
        case SK_ICE_MAGIC:
        case SK_NECROMANCY:
        case SK_FORGECRAFT:
        case SK_SUMMONINGS:
        case SK_ALCHEMY:
        case SK_CONJURATIONS:
        case SK_TRANSLOCATIONS:
        case SK_HEXES:
            return WIND_MAGIC;

        default:
            return WIND_NONE;
    }
}

// Initialize tracking for four winds skills. (Called at game start and in some
// other cases of direct skill changes.)
void init_four_winds()
{
    you.wind_category_weight.init(0);
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
    {
        wind_skill_type wind = _skill_to_wind(sk);
        if (wind == WIND_NONE)
            continue;

        const int sk_lv = you.skill(sk, 10, true, false);
        you.wind_category_weight[wind] = max(you.wind_category_weight[wind], sk_lv);
    }

    // Set the current prevailing wind based on any mutations the player may
    // already have (in case of ties, on file load).
    for (int i = 0; i < 4; ++i)
        if (you.has_mutation(static_cast<mutation_type>(MUT_NORTH_WIND + i)))
            you.prevailing_wind = i;
}

// Checks if the prevailing wind has changed (or is nearing change) and gives
// appropriate messages and mutation adjustments
void update_four_winds(bool force_recheck)
{
    if (you.get_mutation_level(MUT_STAMPEDE) < 2)
        return;

    if (force_recheck)
        init_four_winds();

    wind_skill_type prevailing = WIND_MELEE;
    int prevailing_amount = 0;

    // In case of ties, stay with the wind you already had.
    // (This is especially important once the player reaches 27 in a skill, so
    // that the skill that first reaches that becomes 'locked in'.)
    if (you.prevailing_wind != -1)
    {
        prevailing_amount = you.wind_category_weight[you.prevailing_wind];
        prevailing = static_cast<wind_skill_type>(you.prevailing_wind);
    }

    for (int i = 0; i < 4; ++i)
    {
        if (you.wind_category_weight[i] > prevailing_amount)
        {
            prevailing_amount = you.wind_category_weight[i];
            prevailing = static_cast<wind_skill_type>(i);
        }
    }

    if (you.prevailing_wind != prevailing)
    {
        you.gave_wind_change_warning = false;

        // Lose old wind mutation (if one exists) and gain new one.
        // (Messaging is handled by the mutations themselves.)
        if (you.innate_mutation[MUT_NORTH_WIND + you.prevailing_wind])
        {
            you.innate_mutation[MUT_NORTH_WIND + you.prevailing_wind]--;
            delete_mutation(static_cast<mutation_type>(MUT_NORTH_WIND + you.prevailing_wind), "Changing winds", false, true, false);
        }
        perma_mutate(static_cast<mutation_type>(MUT_NORTH_WIND + prevailing), 1, "Changing winds");
        you.prevailing_wind = prevailing;
    }
    else if (!you.gave_wind_change_warning)
    {
        for (int i = 0; i < 4; ++i)
        {
            if (i == prevailing)
                continue;

            // If the player gained skill in a category that is within 1 level of being
            // the top skill, and has never been warned about this, warn them now.
            if (you.wind_category_inc[i]
                && you.wind_category_weight[i] + 10 >= prevailing_amount)
            {
                mprf(MSGCH_WARN, "You feel the winds around you beginning to shift...");
                you.gave_wind_change_warning = true;
                break;
            }
        }
    }
    // If we've previously given a warning, check to see if a gap has opened up
    // again, even if the player's wind has not actually changed.
    else
    {
        int gap = INT_MAX;
        for (int i = 0; i < 4; ++i)
        {
            if (i == prevailing)
                continue;

            gap = min(gap, you.wind_category_weight[prevailing] - you.wind_category_weight[i]);
        }
        if (gap >= 15)
            you.gave_wind_change_warning = false;
    }

    you.wind_category_inc.init(false);
}

// Calculates the skill points required to reach the training target
// Does not currently consider Ashenzari skill boost for experience currently being gained
// so this may still result in some overtraining
static int _training_target_skill_point_diff(skill_type exsk,
                                             int training_target, bool base)
{
    int target_level = training_target / 10;
    int target_fractional = training_target % 10;
    int target_skill_points;

    if (target_level == MAX_SKILL_LEVEL)
        target_skill_points = skill_exp_needed(target_level, exsk);
    else
    {
        int target_level_points = skill_exp_needed(target_level, exsk);
        int target_next_level_points = skill_exp_needed(target_level + 1, exsk);
        // Round up for any remainder to ensure target is hit
        target_skill_points = target_level_points
            + div_round_up((target_next_level_points - target_level_points)
                            * target_fractional, 10);
    }

    int you_skill_points = you.skill_points[exsk];
    if (!base)
    {
        you_skill_points += get_crosstrain_points(exsk);
        if (ash_has_skill_boost(exsk))
            you_skill_points += ash_skill_point_boost(exsk, training_target);
    }

    int target_skill_point_diff = target_skill_points - you_skill_points;

    int manual_charges = you.skill_manual_points[exsk];
    if (manual_charges > 0)
        target_skill_point_diff -= min(manual_charges, target_skill_point_diff / 2);

    return target_skill_point_diff;
}

// How many skill points can be put into a skill before its training target
// is reached? INT_MAX if it has no unmet target.
static int _skill_points_for_target(skill_type exsk)
{
    int max_points = INT_MAX;
    for (bool base : { false, true })
    {
        const int target = you.get_training_target(exsk, base);
        if (!target || target <= you.skill(exsk, 10, base, false))
            continue;

        const int diff = _training_target_skill_point_diff(exsk, target, base);
        if (diff > 0)
            max_points = min(max_points, diff);
    }
    return max_points;
}

static int _train(skill_type exsk, int max_cost, bool simu)
{
    // This will be added to you.skill_points[exsk];
    int skill_inc = min(you.skill_points_available, max_cost);
    if (!you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        skill_inc = min(skill_inc, _skill_points_for_target(exsk));

    const int max_skill_points = skill_exp_needed(MAX_SKILL_LEVEL, exsk);
    int max_useful_skill_inc = max_skill_points - you.skill_points[exsk];
    skill_inc = min(skill_inc, max_useful_skill_inc);

    if (skill_inc <= 0)
        return 0;

    int bonus = 0;
    // Bonus from manual
    if (you.skill_manual_points[exsk])
    {
        bonus = min<int>(skill_inc, you.skill_manual_points[exsk]);
        int total_skill_inc = skill_inc + bonus;
        if (total_skill_inc > max_useful_skill_inc)
        {
            int decrease = total_skill_inc - max_useful_skill_inc;
            int no_manual_inc = skill_inc - bonus;
            int no_manual_decrease = min(decrease, no_manual_inc);
            skill_inc -= no_manual_decrease;
            decrease -= no_manual_decrease;
            if (decrease)
            {
                int half_decrease = decrease / 2;
                skill_inc -= half_decrease;
                bonus -= decrease - half_decrease;
            }
        }
        you.skill_manual_points[exsk] -= bonus;
        if (!you.skill_manual_points[exsk] && !simu && !crawl_state.simulating_xp_gain)
        {
            mprf("You have finished your manual of %s and %stoss it away.",
                 skill_name(exsk),
                 exsk == SK_THROWING ? "skilfully " : "");
            if (Options.reskill_after_manuals)
                you.should_retrain = true;
        }
    }
    int cost = skill_inc;
    skill_inc += bonus;

    const skill_type old_best_skill = best_skill(SK_FIRST_SKILL, SK_LAST_SKILL);
    const int old_level = you.skill(exsk, 10, true);
    you.skill_points[exsk] += skill_inc;
    you.skill_points_available -= cost;
    ASSERT(you.skill_points_available >= 0);

    if (!simu)
        redraw_skill(exsk, old_best_skill, (you.skill(exsk, 10, true) > old_level));

    you.redraw_experience = true;

    // If this raises the highest skill of one of our skill categories, update it.
    // (We don't check if this changes the prevailing wind until later.)
    if (_skill_to_wind(exsk) != WIND_NONE)
    {
        int sk_val = you.skill(exsk, 10, true, false);
        if (you.wind_category_weight[_skill_to_wind(exsk)] < sk_val)
        {
            you.wind_category_weight[_skill_to_wind(exsk)] = sk_val;
            you.wind_category_inc[_skill_to_wind(exsk)] = true;
        }
    }

    return skill_inc;
}

static int _modified_level_at_points(skill_type sk, int points)
{
    unwind_var<uint8_t> level(you.skills[sk],
                              calc_skill_level_change(sk, you.skills[sk], points));
    unwind_var<unsigned int> skill_points(you.skill_points[sk], points);
    return you.skill(sk, 10, false, false);
}

int max_modified_skill_level(skill_type sk)
{
    return _modified_level_at_points(sk, skill_exp_needed(MAX_SKILL_LEVEL, sk));
}

// The skill points required to reach a certain base skill level.
int skill_points_for_base_level(skill_type skill, int scaled_level)
{
    if (scaled_level > MAX_SKILL_LEVEL * 10)
        scaled_level = MAX_SKILL_LEVEL * 10;

    int level = scaled_level / 10;
    int fractional = scaled_level % 10;

    unsigned int target = skill_exp_needed(level, skill);
    if (fractional)
    {
        int next_level_cost = skill_exp_needed(level + 1, skill);
        int one_level_cost = next_level_cost - target;
        target += div_round_up(one_level_cost * fractional, 10);
    }

    return target;
}

// The skill points required to reach a certain modified skill level.
// -1 if this level is unreachable due to reductions (e.g. from jademantle).
int skill_points_for_level(skill_type sk, int scaled_level)
{
    if (max_modified_skill_level(sk) < scaled_level)
        return -1;

    int lo = 0;
    int hi = skill_exp_needed(MAX_SKILL_LEVEL, sk);
    while (lo < hi)
    {
        const int mid = lo + (hi - lo) / 2;
        if (_modified_level_at_points(sk, mid) >= scaled_level)
            hi = mid;
        else
            lo = mid + 1;
    }
    return lo;
}

// Returns the amount your skill experience would have to change by for your
// skill points to change by the given amount
int skill_experience_for_skill_points(int skill_points)
{
    int skill_cost_level = you.skill_cost_level;
    int skill_exp_spent = you.skill_exp_spent;
    int result = 0;
    while (skill_points > 0)
    {
        int cost_for_one_sp = calc_skill_cost(skill_cost_level);
        int sp_gain = skill_points;
        if (skill_cost_level < MAX_SKILL_COST_LEVEL)
        {
            int next_cost_level = skill_cost_needed(skill_cost_level + 1);
            int max_cost = next_cost_level - skill_exp_spent;
            int max_sp_gain = div_round_up(max_cost, cost_for_one_sp);
            sp_gain = min(sp_gain, max_sp_gain);
        }
        int cost = sp_gain * cost_for_one_sp;
        skill_points -= sp_gain;
        result += cost;
        skill_exp_spent += cost;
        skill_cost_level = calc_skill_cost_level(skill_exp_spent,
                                                 skill_cost_level);
    }
    while (skill_points < 0)
    {
        int cost = calc_skill_cost(skill_cost_level);
        int cost_level_start = (int)skill_cost_needed(skill_cost_level);
        if (skill_exp_spent < cost_level_start + cost)
        {
            if (skill_cost_level <= 1)
            {
                result -= skill_exp_spent;
                break;
            }
            int previous_level = skill_cost_level - 1;
            int previous_cost = calc_skill_cost(skill_cost_level);
            if (skill_exp_spent < cost_level_start + previous_cost)
            {
                skill_cost_level = previous_level;
                cost = previous_cost;
            }
        }
        skill_points++;
        skill_exp_spent -= cost;
        result -= cost;
    }
    return result;
}

static int _skill_points_for_level(skill_type skill, int scaled_amount,
                                   bool base_only)
{
    int target = base_only ? skill_points_for_base_level(skill, scaled_amount) :
                             skill_points_for_level(skill, scaled_amount);
    if (target < 0)
        return 0;

    int skill_points_needed = target - (int)you.skill_points[skill];
    // This assumes that the manual won't run out part way through, presumably
    // because we don't want to let the player know how long it has remaining
    if (!base_only && you.skill_manual_points[skill] && skill_points_needed > 0)
        skill_points_needed = div_round_up(skill_points_needed, 2);
    return skill_points_needed;
}

/**
 * Calculate the difference in skill points and skill xp for new skill level
 * `amount`.
 *
 * If `base_only` is false, this will produce an estimate only. Otherwise, it is
 * exact. This function is used in both estimating skill targets, and in
 * actually changing skills. It will work both for cases where the new skill
 * level is greater, and where it is less, than the current level.
 *
 * @param skill the skill to calculate for.
 * @param amount the new skill level for `skill`.
 * @param scaled_training how to scale the training values (for estimating what
 *          happens when other skills are being trained).
 * @param base_only whether to calculate on actual unmodified skill levels, or
 *          use various bonuses that apply on top of these (crosstraining, ash,
 *          manuals).
 *
 * @return a pair consisting of the difference in skill points, and the
 *          difference in skill xp.
 */
skill_diff skill_level_to_diffs(skill_type skill,
                                double amount,
                                int scaled_training,
                                bool base_only)
{
    // TODO: should `amount` be fixed point to start with?
    int scaled_amount = (int)(amount * 10);
    int sp_needed = _skill_points_for_level(skill, scaled_amount, base_only);
    sp_needed = div_round_up(sp_needed * 100, scaled_training);
    int skill_xp_need = skill_experience_for_skill_points(sp_needed);
    return skill_diff(sp_needed, skill_xp_need);
}

void set_skill_level(skill_type skill, double amount)
{
    double level;
    modf(amount, &level);

    skill_diff diffs = skill_level_to_diffs(skill, amount);

    you.skills[skill] = level;
    you.skill_points[skill] += diffs.skill_points;
    you.skill_exp_spent += diffs.skill_experience;
#ifdef DEBUG_TRAINING_COST
    dprf("Change (total): %d skp (%d), %d xp (%d)",
        diffs.skill_points, you.skill_points[skill],
        diffs.skill_experience, you.skill_exp_spent);
#endif

    check_skill_cost_change();

    // need to check them all, to handle crosstraining.
    check_training_targets();
}

// Sets a level to the specified level, but does't trigger any of the effects
// that usually happen on setting it such as meeting skill targets. The skill
// can then be restored by setting you.skills[skill] and you.skill_points[skill]
// to their starting values.
void preview_skill_level(skill_type skill, int scaled_level)
{
    int sp_needed = skill_points_for_base_level(skill, scaled_level);
    you.skills[skill] = scaled_level / 10;
    you.skill_points[skill] = sp_needed;
}

int get_skill_progress(skill_type sk, int level, int points, int scale)
{
    if (level >= MAX_SKILL_LEVEL)
        return 0;

    const int needed = skill_exp_needed(level + 1, sk);
    const int prev_needed = skill_exp_needed(level, sk);
    if (needed == 0) // invalid race, legitimate at startup
        return 0;
    // A scale as small as 92 would overflow with 31 bits if skill_rdiv()
    // is involved: needed can be 91985, skill_rdiv() multiplies by 256.
    const int64_t amt_done = points - prev_needed;
    int prog = amt_done * scale / (needed - prev_needed);

    ASSERT(prog >= 0);

    return prog;
}

int get_skill_progress(skill_type sk, int scale)
{
    return get_skill_progress(sk, you.skills[sk], you.skill_points[sk], scale);
}

int get_skill_percentage(const skill_type x)
{
    return get_skill_progress(x, 100);
}

/**
 * Get a training target for a skill.
 *
 * @param sk the skill to set
 * @param base whether to get the base target, rather than the modified one.
 * @return the current target, scaled by 10 -- so between 0 and 270.
 *         0 means no target.
 */
int player::get_training_target(const skill_type sk, bool base) const
{
    const auto &targets = base ? base_training_targets : training_targets;
    ASSERT_LESS(targets[sk], 271);
    return targets[sk];
}

/**
 * Set a training target for a skill.
 *
 * @param sk the skill to set
 * @param target the new target, between 0.0 and 27.0.  0.0 means no target.
 * @param base whether to set the base target, rather than the modified one.
 */
bool player::set_training_target(const skill_type sk, const double target,
                                 bool announce, bool base)
{
    return set_training_target(sk, (int) round(target * 10), announce, base);
}

void player::clear_training_targets(bool base)
{
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
        set_training_target(sk, 0, false, base);
}

void player::clear_all_training_targets()
{
    clear_training_targets(false);
    clear_training_targets(true);
}

/**
 * Set a training target for a skill, scaled by 10.
 *
 * @param sk the skill to set
 * @param target the new target, scaled by ten, so between 0 and 270.  0 means
 *               no target.
 * @param base whether to set the base target, rather than the modified one.
 *               Setting one kind of target clears the other kind.
 *
 * @return whether setting the target succeeded.
 */
bool player::set_training_target(const skill_type sk, const int target,
                                 bool announce, bool base)
{
    auto &targets = base ? base_training_targets : training_targets;
    if (target > 270) // if target is above 270, reject with an error
    {
        mpr("Your training target must be 27 or below!");
        return false;
    }
    const int ranged_target = min(max((int) target, 0), 270);
    if (announce && ranged_target != (int) targets[sk])
    {
        if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
            mpr("You can't set training targets!");
        else if (ranged_target == 0)
        {
            mprf("Clearing the %sskill training target for %s.",
                 base ? "base " : "", skill_name(sk));
        }
        else
        {
            mprf("Setting a %sskill training target for %s at %d.%d.",
                 base ? "base " : "", skill_name(sk),
                 ranged_target / 10, ranged_target % 10);
        }
    }
    if (!can_enable_skill(sk)) // checks for gnolls
    {
        targets[sk] = 0;
        return false;
    }
    // Clear the other kind of target (base/modified)
    if (ranged_target)
        set_training_target(sk, 0, announce, !base);

    targets[sk] = ranged_target;
    return true;
}

const char *skill_name(skill_type which_skill)
{
    ASSERT(which_skill < NUM_SKILLS);
    return skill_titles[which_skill][0];
}

const char * skill_abbr(skill_type which_skill)
{
    ASSERT(which_skill < NUM_SKILLS);
    return skill_titles[which_skill][6];
}

/**
 * Get a skill_type from an (exact, case-insensitive) skill name.
 *
 * @return a valid skill_type, or SK_NONE on failure.
 *
 * @see skill_from_name for a non-exact version.
 */
skill_type str_to_skill(const string &skill)
{
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
        if (lowercase_string(skill) == lowercase_string(skill_titles[sk][0]))
            return sk;

    return SK_NONE;
}

/**
 * Get a skill_type from a skill name.
 *
 * @return a valid skill_type, or SK_FIGHTING on failure.
 */
skill_type str_to_skill_safe(const string &skill)
{
    // legacy behaviour -- ensure that a valid skill is returned.
    skill_type sk = str_to_skill(skill);
    if (sk == SK_NONE)
        return SK_FIGHTING;
    else
        return sk;
}

static string _stk_weight(species_type species)
{
    if (species::size(species) == SIZE_LARGE || species == SP_COGLIN)
        return "Heavy";
    else if (species::size(species, PSIZE_BODY) == SIZE_LARGE)
        return "Cruiser";
    else if (species::size(species) == SIZE_SMALL || species == SP_TENGU)
        return "Feather";
    else if (species::size(species) == SIZE_LITTLE)
        return "Fly";
    else if (species::is_elven(species))
        return "Light";
    else
        return "Middle";
}

unsigned get_skill_rank(unsigned skill_lev)
{
    // Translate skill level into skill ranking {dlb}:
    return (skill_lev <= 7)  ? 0 :
                           (skill_lev <= 14) ? 1 :
                           (skill_lev <= 20) ? 2 :
                           (skill_lev <= 26) ? 3
                           /* level 27 */    : 4;
}

// A unique title depending on the day that the current game was started.
// (With titles rotating each day, in a 27 day cycle.)
static const char *xom_title[27] =
{
    "Xom's Canvas",
    "Aleatoric Ace",
    "Hand of Misfortune",
    "Avatar of the Absurd",
    "Heavens' Harlequin",
    "Bringer of Disorder",
    "Hopelessly Reckless",
    "Calamity-Blessed",
    "Living Farce",
    "Champion of Folly",
    "Lord of Playthings",
    "Circus Champion",
    "Prime Anarchist",
    "Unburdened By Reality",
    "Connoisseur of Chaos",
    "Procedurally Generated",
    "Crown Chesspiece",
    "Profoundly Silly",
    "Dismantled Masterpiece",
    "Ringmaster's Favourite",
    "Divine Plaything",
    "Riotous Rainbow",
    "Extremely Free Spirit",
    "Stunt@genus@",
    "Godsjester",
    "Whimsical Wunderkind",
    "Survivor of Endless Pranks",
};

/**
 * Special conduct skill title tracking, extending the range of skill titles
 * beyond what's covered in skill_title_by_rank. These titles are used only if
 * "conducts" are enabled by that function, which excludes titles for player
 * ghosts until someone wants to enable that, but allows going beyond the
 * stat/skill/god paradigm of that function.
 *
 * When adding titles here, try to avoid "covering" the entirety of normal skill
 * titles (ie don't add a lorekeeper title based on the tournament banner
 * because it invalidates a large number of low skill level titles)
 *
 * Also, try to make the conducts interesting and challenging, not annoying,
 * since some players like to chase titles.
 */
string special_conduct_title(skill_type best_skill, uint8_t skill_rank)
{
    string title;

    // All gem runs, as per the graceful banner (graceful seems a weird title)
    if (gems_held_intact() >= 11)
        return "Flawless";

    // A very hard version of the ascetic banner
    if (you.experience_level > 17
        && !you.action_count.count(make_pair(CACT_USE, caction_compound(OBJ_POTIONS)))
        && !you.action_count.count(make_pair(CACT_USE, caction_compound(OBJ_SCROLLS))))
    {
        return "True Ascetic";
    }

    // All rune deathless felid
    if (you.species == SP_FELID && runes_in_pack() >= you.obtainable_runes && you.deaths == 0)
        return "Incurious";

    // A harder version of the ruthless efficiency banner
    if (you.experience_level < 19 && player_has_orb())
        return "Ruthless";

    // Shopless, with Gozag
    if (you_worship(GOD_GOZAG) && you.experience_level > 17
        && you.attribute[ATTR_PURCHASES] == 0)
    {
        return "Miser";
    }

    // all runes with a zealot without ever abandoning
    if (runes_in_pack() >= you.obtainable_runes && you.char_class == JOB_CHAOS_KNIGHT
        && you_worship(GOD_XOM) && you.worshipped[GOD_XOM] == 1)
    {
        return "Chaos Fanatic";
    }

    if (runes_in_pack() >= you.obtainable_runes && you.char_class == JOB_CINDER_ACOLYTE
        && you_worship(GOD_IGNIS) && you.worshipped[GOD_IGNIS] == 1)
    {
        return "Keeper of the Flame";
    }

    // Form conduct titles. These require exclusively using a form after a
    // certain level threshold (XL 8/11/14/17/20, depending on form tier),
    // possibly with some other requirement.
    // Put the form exclusivity check last because it requires a lot of computation.
    switch (you.default_form)
    {
    case transformation::walking_scroll:
        if (player_exclusively_used_form_since(8) && you.experience_level > 17)
            return "Papyrus Preeminent";
        break;
    case transformation::vision:
        if (best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(8))
        {
            if (you.species == SP_KOBOLD)
                return "Farsighted";
            return "Veil Piercer";
        }
        break;
    case transformation::hypnogecko:
        if (you.species == SP_FELID && best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(8))
            return "Leopard Gecko";
        break;
     case transformation::quill:
        if (you.species == SP_SPRIGGAN && best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(8))
            return "Hedgehog";
        break;
    case transformation::spore:
        if (you.species == SP_FORMICID && best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(11))
            return "Cordyceps Champion";
        break;
    case transformation::medusa:
        if (best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(11))
            return species::name(you.species, species::SPNAME_GENUS) + " O' War";
        break;
    case transformation::sun_scarab:
        if (best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(11))
            return "Who Moves the Sun";
        break;
    case transformation::rime_yak:
        if (best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(11))
            return "Little Ice Age";
        break;
    case transformation::mistmane:
        if (you.species == SP_ONI
            && best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(11))
        {
            return "Brewmaster";
        }
        break;
    case transformation::spider:
        if (best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(14))
            return "Arachnophile";
        break;
    case transformation::werewolf:
        if (best_skill == SK_SHAPESHIFTING && skill_rank == 5
            && player_exclusively_used_form_since(14))
        {
            // Okawaru, or Ru sac love
            if (you.allies_forbidden())
                return "Lone Wolf";
            return "Apex Predator";
        }
        break;
    case transformation::serpent:
        if (best_skill == SK_SHAPESHIFTING && skill_rank == 5
            && player_exclusively_used_form_since(14))
        {
            return "Whose Coils Crush All";
        }
        break;
    case transformation::eel_hands:
        if (you_worship(GOD_JIYVA) && piety_rank(you.raw_piety) >= 6
            && best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(14))
        {
            return "Jellied Eel";
        }
        break;
    case transformation::maw:
        if (best_skill == SK_SHAPESHIFTING && player_exclusively_used_form_since(14))
        {
            if (you.species == SP_GALE_CENTAUR && !is_good_god(you.religion))
                return "Black Horse"; // Famine
            else if (you.species == SP_MERFOLK)
                return "Piranha";

            return "Insatiable";
        }
        break;
    case transformation::aqua:
        if (best_skill == SK_SHAPESHIFTING && skill_rank == 5
            && player_exclusively_used_form_since(14))
        {
            if (you.species == SP_GALE_CENTAUR)
                return "Hippocampus";
            return "Tideshaper";
        }
        break;
    case transformation::fortress_crab:
        if (best_skill == SK_SHAPESHIFTING && skill_rank == 5
            && player_exclusively_used_form_since(14))
        {
            return "Pinnacle of Evolution";
        }
        break;
    case transformation::sphinx:
        if (you.species == SP_HUMAN && best_skill == SK_SHAPESHIFTING
            && player_exclusively_used_form_since(17))
        {
            return "Riddle's Answer";
        }
        break;
    case transformation::vampire:
        if (best_skill == SK_SHAPESHIFTING && skill_rank == 5
            && player_exclusively_used_form_since(17))
        {
            return "Bloodprince";
        }
        break;
    case transformation::dragon:
        if (species::is_draconian(you.species) && best_skill == SK_SUMMONINGS
            && skill_rank == 5 && player_exclusively_used_form_since(17))
        {
            return "Dragonlord";
        }
        break;
    case transformation::hive:
        if (best_skill == SK_SHAPESHIFTING && skill_rank == 5
            && player_exclusively_used_form_since(17))
        {
            if (you_worship(GOD_TROG))
                return "Beeserker";
            return "Endless Swarm";
        }
        break;
    case transformation::statue:
        if (you.species == SP_MINOTAUR && you_worship(GOD_GOZAG)
            && you.gold >= 10000 && player_exclusively_used_form_since(17))
        {
            return "Golden Calf";
        }
        break;
    case transformation::blade:
        if ((best_skill == SK_SHORT_BLADES || best_skill == SK_LONG_BLADES)
            && skill_rank == 5 && player_exclusively_used_form_since(17))
        {
            return "Hundred Blades";
        }
        break;
    case transformation::storm:
        if (you_worship(GOD_QAZLAL) && piety_rank(you.raw_piety) >= 6
            && player_exclusively_used_form_since(20))
        {
            return "Storm of the Century";
        }
        break;
    case transformation::death:
        if (you.species == SP_GALE_CENTAUR && player_exclusively_used_form_since(20))
            return "Pale Horse"; // Needs no introduction
        break;
    default:
        break;
    }

    // Those who joined Xom by XL 8 and never left get a title that varies based
    // on the day the game was started. (This isn't really a 'challenge' in the
    // same sense as most of these, but is in this function because it is
    // player-centric and doesn't work for ghosts.)
    if (you_worship(GOD_XOM) && you.worshipped[GOD_XOM] == 1
        && best_skill == SK_FIGHTING && skill_rank == 5
        && you.props.exists(XOM_EARLY_JOIN_KEY))
    {
        const int day = (you.birth_time / 86400) % 27;
        return xom_title[day];
    }

    return title;
}

// XX should at least some of this be in species.cc?

/**
 * What title will the player get at the given rank of the given skill?
 *
 * @param best_skill    The skill used to determine the title.
 * @param skill_rank    The player's rank in the given skill.
 * @param species       The player's species.
 * @param dex           The player's base dexterity
 * @param str           The player's base strength
 * @param intel         The player's base intelligence
 * @param god           The god_type of the god the player follows.
 * @param piety         The player's piety with the given god.
 * @param conducts      Whether or not to check "special" conduct titles
 * @return              An appropriate and/or humorous title.
 */
string skill_title_by_rank(skill_type best_skill, uint8_t skill_rank,
                           species_type species, int dex, int str, int intel,
                           god_type god, int piety, bool conducts)
{

    // paranoia
    if (is_invalid_skill(best_skill))
        return "Adventurer";

    // Increment rank by one to "skip" skill name in array {dlb}:
    ++skill_rank;

    string result;

    if (best_skill < NUM_SKILLS)
    {
        switch (best_skill)
        {
        case SK_FIGHTING:
            if (species == SP_HUMAN && skill_rank == 5 && god == GOD_MAKHLEB)
                result = "Hell Knight";
            else if (species == SP_HUMAN && skill_rank == 5 && god == GOD_YREDELEMNUL)
                result = "Death Knight";
            else if (species == SP_GALE_CENTAUR && skill_rank == 5 && !is_good_god(god))
                result = "White Horse"; // Conquest, rather than Conqueror
            break;

        case SK_UNARMED_COMBAT:
            if (species == SP_MUMMY && skill_rank == 5)
                result = "Pharaoh";
            else if (species == SP_FELID)
                result = claw_and_tooth_titles[skill_rank];
            else if (species == SP_OCTOPODE && skill_rank == 4)
                result = "Crusher";
            else if (species == SP_OCTOPODE && skill_rank == 5)
                result = "Kraken";
            else if (species == SP_ONI && skill_rank == 5)
                result = "Yokozuna";
            else if (str >= dex && (species == SP_DJINNI || species == SP_POLTERGEIST)
                        && skill_rank == 5)
            {
                result = "Weightless Champion";
            }
            else if (str > intel + dex && species == SP_DEMIGOD
                        && skill_rank == 5)
            {
                result = "Herculean";
            }
            else
            {
                result = dex > str ? martial_arts_titles[skill_rank]
                                    : skill_titles[best_skill][skill_rank];
            }
            break;

        case SK_SHORT_BLADES:
            if (species::is_elven(species) && skill_rank == 5)
                result = "Blademaster";
            break;

        case SK_LONG_BLADES:
            if (species == SP_MERFOLK && skill_rank == 5)
                result = "Swordfish";
            break;

        case SK_ARMOUR:
            if (species == SP_TROLL && skill_rank == 5)
                result = "Iron Troll";
            else if (species == SP_COGLIN && skill_rank == 5)
                result = "Iron Golem";
            break;

        case SK_SHIELDS:
            if (species == SP_SPRIGGAN && skill_rank > 3)
                result = "Defender";
            else if (species == SP_POLTERGEIST && skill_rank == 5)
                result = "Polterguardian";
            break;

        case SK_RANGED_WEAPONS:
            if (species::is_elven(species) && skill_rank == 5)
                result = "Master Archer";
            break;

        case SK_THROWING:
            if (species == SP_POLTERGEIST && skill_rank == 5)
                result = "Undying Armoury";
            break;

        case SK_SPELLCASTING:
            if (species == SP_DJINNI && skill_rank == 5)
                result = "Wishgranter";
            else if (species == SP_COGLIN && skill_rank == 5)
                result = "Cogmind";
            else if (species == SP_DEMIGOD && skill_rank == 5)
                result = "Ascendant";
            else if (god == GOD_SIF_MUNA)
                result = god_title(god, species, piety);
            break;

        case SK_CONJURATIONS:
            // Stay safe, Winslem :(
            if (species == SP_TROLL && skill_rank > 3)
                result = "Wallbreaker";
            break;

        // For all draconian titles, intentionally don't restrict by drac
        // colour to avoid frustrating players deliberately trying for these
        case SK_HEXES:
            if (species::is_draconian(species) && skill_rank == 5)
                result = "Faerie Dragon";
            else if (species == SP_MERFOLK && skill_rank == 5)
                result = "Siren";
            break;

        case SK_NECROMANCY:
            if (species == SP_COGLIN && skill_rank == 5)
                result = "Necromech";
            else if (species == SP_SPRIGGAN && skill_rank == 5)
                result = "Petite Mort";
            else if (species == SP_VINE_STALKER && skill_rank == 5)
                result = "Corpseflower";
            else if (god == GOD_KIKUBAAQUDGHA)
                result = god_title(god, species, piety);
            break;

        case SK_FORGECRAFT:
            if (species == SP_BARACHI && skill_rank == 5)
                result = "Frogwright";
            else if (species == SP_MOUNTAIN_DWARF && skill_rank == 5)
                result = "Godsmith";
            break;

        case SK_SUMMONINGS:
            if (is_evil_god(god))
            {
                // retro goody-bag for decidedly non-goodies
                if (skill_rank == 4)
                    result = "Demonologist";
                else if (skill_rank == 5)
                    result = "Hellbinder";
            }
            break;

        case SK_TRANSLOCATIONS:
            if (species == SP_FORMICID && skill_rank == 5)
                result = "Teletunneler";
            else if (species == SP_POLTERGEIST && skill_rank == 5)
                result = "Spatial Maelstrom";
            break;

        case SK_ALCHEMY:
            if (species::is_draconian(species) && skill_rank == 5)
                result = "Swamp Dragon";
            else if (species == SP_GALE_CENTAUR && is_evil_god(god))
                result = "Nuckelavee";
            break;

        case SK_FIRE_MAGIC:
            if (species::is_draconian(species) && skill_rank == 5)
                result = "Fire Dragon";
            else if (species == SP_MUMMY && skill_rank == 5)
                result = "Highly Combustible";
            else if (species == SP_GARGOYLE && skill_rank == 5)
                result = "Molten";
            else if (species == SP_DJINNI && skill_rank == 5)
                result = "Smokeless Flame";
            else if (species == SP_POLTERGEIST && skill_rank == 5)
                result = "Fire Storm";
            break;

        case SK_ICE_MAGIC:
            if (species::is_draconian(species) && skill_rank == 5)
                result = "Ice Dragon";
            else if (species == SP_DJINNI && skill_rank == 5)
                result = "Marid";
            else if (species == SP_POLTERGEIST && skill_rank == 5)
                result = "Polar Vortex";
            break;

        case SK_AIR_MAGIC:
            if (species::is_draconian(species) && skill_rank == 5)
                result = "Storm Dragon";
            else if (species == SP_POLTERGEIST && skill_rank == 5)
                result = "Twister";
            break;

        case SK_EARTH_MAGIC:
            if (species::is_draconian(species) && skill_rank == 5)
                result = "Iron Dragon";
            break;

        case SK_STEALTH:
            if (species == SP_DEMIGOD && skill_rank == 5)
                result = "Thief of Divinity";
            break;

        case SK_SHAPESHIFTING:
            if (species == SP_FELID && skill_rank == 5)
                result = "Copycat";
            break;

        case SK_INVOCATIONS:
            if (species == SP_MUMMY && skill_rank == 5 && god == GOD_GOZAG)
                result = "Royal Mummy";
            else if (species == SP_MUMMY && skill_rank == 5 && god == GOD_NEMELEX_XOBEH)
                result = "Forbidden One";
            else if (species == SP_DEMONSPAWN && skill_rank == 5 && is_evil_god(god))
                result = "Blood Saint";
            else if (species == SP_MUMMY && skill_rank == 5 && god == GOD_USKAYAW)
                result = "Necrodancer";
            else if (species::is_draconian(species) && skill_rank == 5 && is_good_god(god))
                result = "Pearl Dragon";
            else if (species == SP_GALE_CENTAUR && skill_rank == 5 && god == GOD_TROG)
                result = "Red Horse"; // War
            else if (species == SP_GARGOYLE && skill_rank == 5 && god == GOD_JIYVA)
                result = "Rockslime";
            else if (species == SP_VINE_STALKER && skill_rank == 5 && god == GOD_NEMELEX_XOBEH)
                result = "Black Lotus";
            else if (species == SP_VINE_STALKER && skill_rank == 5 && god == GOD_DITHMENOS)
                result = "Nightshade";
            else if (species == SP_COGLIN && skill_rank == 5 && god == GOD_FEDHAS)
                result = "Cobgoblin"; // hm.
            else if (species == SP_REVENANT && skill_rank == 5 && god == GOD_XOM)
                result = "Laughing Skull";
            else if (species == SP_REVENANT && skill_rank == 5 && god == GOD_USKAYAW)
                result = "Danse Macabre";
            else if ((species == SP_MERFOLK || species == SP_OCTOPODE)
                && skill_rank == 5 && god == GOD_LUGONU)
            {
                result = "Abyssopelagic";
            }
            else if (species == SP_OCTOPODE && skill_rank == 5 && is_evil_god(god))
                result = "Leviathan";
            else if (god != GOD_NO_GOD)
                result = god_title(god, species, piety);
            else if (species == SP_BARACHI)
            {
                // C.f. the barachi species lore, true believers!
                result = "God-Hated";
            }
            break;

#if TAG_MAJOR_VERSION == 34
        case SK_EVOCATIONS:
            if (god == GOD_PAKELLAS)
                result = god_title(god, species, piety);
            break;
#endif

        default:
            break;
        }
        // Make sure the traitor induced title overrides under penance
        if (you.attribute[ATTR_TRAITOR] > 0)
        {
            god_type betrayed_god = static_cast<god_type>(
                you.attribute[ATTR_TRAITOR]);

            // good gods shouldn't traitor title you unless wrath is active
            if (!is_good_god(betrayed_god) || active_penance(betrayed_god))
                result = god_title(betrayed_god, species, 0);
        }

        if (conducts)
        {
            string conduct = special_conduct_title(best_skill, skill_rank);
            if (!conduct.empty())
                result = conduct;
        }

        if (result.empty())
            result = skill_titles[best_skill][skill_rank];
    }

    const map<string, string> replacements =
    {
        { "Adj", species::name(species, species::SPNAME_ADJ) },
        { "Genus", species::name(species, species::SPNAME_GENUS) },
        { "genus", lowercase_string(species::name(species, species::SPNAME_GENUS)) },
        { "Genus_Short", species == SP_DEMIGOD ? "God" :
                           species::name(species, species::SPNAME_GENUS) },
        { "Walker", species::walking_title(species) + "er" },
        { "Weight", _stk_weight(species) },
    };

    return replace_keys(result, replacements);
}

/** What is the player's current title.
 *
 *  @param use_prefix whether to prepend the title's prefix (usually 'the'),
 *                    along with leading spacing.
 *  @returns the title.
 */
string player_title(bool use_prefix)
{
    const skill_type best = best_skill(SK_FIRST_SKILL, SK_LAST_SKILL);
    const string title =
            skill_title_by_rank(best, get_skill_rank(you.skills[best]));
    const string prefix = !use_prefix ? "" : player_title_prefix(title);
    return prefix + title;
}

// Note: Must including leading spacing, where appropriate, for proper UI formatting.
string player_title_prefix(const string& title)
{
    if (title == "Petite Mort")
        return " La ";
    else if (title == "Ex Machina")
        return " ";
    else if (title == "Hundred Blades")
        return " of a ";
    else if (title == "Xom's Canvas"
             || title == "Unburdened By Reality"
             || title == "Survivor of Endless Pranks"
             || title.rfind("Who", 0) == 0)
        return ", ";
    else
        return " the ";
}

skill_type best_skill(skill_type min_skill, skill_type max_skill,
                      skill_type excl_skill)
{
    ASSERT(min_skill < NUM_SKILLS);
    ASSERT(max_skill < NUM_SKILLS);
    skill_type ret = SK_FIGHTING;
    unsigned int best_skill_level = 0;
    unsigned int best_position = 1000;

    for (int i = min_skill; i <= max_skill; i++)
    {
        skill_type sk = static_cast<skill_type>(i);
        if (sk == excl_skill)
            continue;

        const unsigned int skill_level = you.skill(sk, 10, true);
        if (skill_level > best_skill_level)
        {
            ret = sk;
            best_skill_level = skill_level;
            best_position = you.skill_order[sk];

        }
        else if (skill_level == best_skill_level
                 && you.skill_order[sk] < best_position)
        {
            ret = sk;
            best_position = you.skill_order[sk];
        }
    }

    return ret;
}

// Calculate the skill_order array from scratch.
//
// The skill order array is used for breaking ties in best_skill.
// This is done by ranking each skill by the order in which it
// has attained its current level (the values are the number of
// skills at or above that level when the current skill reached it).
//
// In this way, the skill which has been at a level for the longest
// is judged to be the best skill (thus, nicknames are sticky)...
// other skills will have to attain the next level higher to be
// considered a better skill (thus, the first skill to reach level 27
// becomes the characters final nickname). -- bwr
void init_skill_order()
{
    for (skill_type si = SK_FIRST_SKILL; si < NUM_SKILLS; ++si)
    {
        const unsigned int i_points = you.skill_points[si]
                                      / species_apt_factor(si);

        you.skill_order[si] = 0;

        for (skill_type sj = SK_FIRST_SKILL; sj < NUM_SKILLS; ++sj)
        {
            if (si == sj)
                continue;

            const unsigned int j_points = you.skill_points[sj]
                                          / species_apt_factor(sj);

            if (you.skills[sj] == you.skills[si]
                && (j_points > i_points
                    || (j_points == i_points && sj > si)))
            {
                you.skill_order[si]++;
            }
        }
    }
}

bool is_removed_skill(skill_type skill)
{
#if TAG_MAJOR_VERSION == 34
    switch (skill)
    {
    case SK_STABBING:
    case SK_TRAPS:
    case SK_CHARMS:
    case SK_SLINGS:
    case SK_CROSSBOWS:
        return true;
    default:
        break;
    }
#else
    UNUSED(skill);
#endif
    return false;
}

skill_type random_skill()
{
    skill_type skill;

    do
    {
        skill =
            static_cast<skill_type>(random2(NUM_SKILLS));
    }
    while (is_removed_skill(skill));

    return skill;
}

static map<skill_type, mutation_type> skill_sac_muts = {
    { SK_AIR_MAGIC,      MUT_NO_AIR_MAGIC },
    { SK_FIRE_MAGIC,     MUT_NO_FIRE_MAGIC },
    { SK_EARTH_MAGIC,    MUT_NO_EARTH_MAGIC },
    { SK_ICE_MAGIC,      MUT_NO_ICE_MAGIC },
    { SK_ALCHEMY,        MUT_NO_ALCHEMY_MAGIC },
    { SK_HEXES,          MUT_NO_HEXES_MAGIC },
    { SK_TRANSLOCATIONS, MUT_NO_TRANSLOCATION_MAGIC },
    { SK_CONJURATIONS,   MUT_NO_CONJURATION_MAGIC },
    { SK_NECROMANCY,     MUT_NO_NECROMANCY_MAGIC },
    { SK_FORGECRAFT,     MUT_NO_FORGECRAFT_MAGIC },
    { SK_SUMMONINGS,     MUT_NO_SUMMONING_MAGIC },

    { SK_DODGING,        MUT_NO_DODGING },
    { SK_ARMOUR,         MUT_NO_ARMOUR_SKILL },
    { SK_EVOCATIONS,     MUT_NO_ARTIFICE },
    { SK_STEALTH,        MUT_NO_STEALTH },
    { SK_SHAPESHIFTING,  MUT_NO_FORMS },
};

bool can_sacrifice_skill(mutation_type mut)
{
    for (auto sac : skill_sac_muts)
        if (sac.second == mut)
            return species_apt(sac.first) != UNUSABLE_SKILL;
    return true;
}

static bool _is_sacrificed_skill(skill_type skill)
{
    auto mut = skill_sac_muts.find(skill);
    if (mut != skill_sac_muts.end() && you.has_mutation(mut->second))
        return true;
    // shields isn't in the big map because shields being useless doesn't
    // imply that missing hand is meaningless. likewise for summoning magic
    // vs. ability to have friendlies at all.
    if (skill == SK_SHIELDS && you.get_mutation_level(MUT_MISSING_HAND)
        || skill == SK_SUMMONINGS && you.get_mutation_level(MUT_NO_LOVE))
    {
        return true;
    }
    return false;
}

bool is_forbidden_skill(skill_type skill)
{
    return is_magic_skill(skill)
           && god_forbids_training_magic(you.religion)
           && !you.has_mutation(MUT_DISTRIBUTED_TRAINING);
}

bool is_useless_skill(skill_type skill, bool include_god)
{
    return is_removed_skill(skill)
       || _is_sacrificed_skill(skill)
       || species_apt(skill) == UNUSABLE_SKILL
       || (include_god && is_forbidden_skill(skill));
}

/// Does the player have trainable skills?
bool trainable_skills()
{
    for (skill_type i = SK_FIRST_SKILL; i < NUM_SKILLS; ++i)
    {
        skill_type sk = static_cast<skill_type>(i);
        if (can_enable_skill(sk))
            return true;
    }

    return false;
}

// Currently only for ABIL_BEOGH_SMITING, see ability.cc::_beogh_smiting_power
int skill_bump(skill_type skill, int scale, bool allow_random)
{
    const int sk = allow_random ? you.skill_rdiv(skill, scale)
                                : you.skill(skill, scale);
    return sk + min(sk, 3 * scale);
}

// What aptitude value corresponds to doubled skill learning
// (i.e., old-style aptitude 50).
#define APT_DOUBLE 4

float apt_to_factor(int apt)
{
    return 1 / exp(log(2) * apt / APT_DOUBLE);
}

static int _modulo_skill_cost(int modulo_level)
{
    return 25 * modulo_level * (modulo_level + 1);
}

static bool exp_costs_initialized = false;
static int _get_skill_cost_for(int level)
{
    static int skill_cost_table[28];
    const int breakpoints[3] = { 9, 18, 26 };
    if (!exp_costs_initialized)
    {
        for (int skill_level = 0; skill_level < 28; skill_level++)
        {
            skill_cost_table[skill_level] = _modulo_skill_cost(skill_level);
            for (int break_idx = 0; break_idx < (int)ARRAYSZ(breakpoints); ++break_idx)
            {
                const int breakpoint = breakpoints[break_idx];
                if (skill_level <= breakpoint)
                    break;
                skill_cost_table[skill_level] += _modulo_skill_cost(skill_level - breakpoint) / 2;
            }
        }
        exp_costs_initialized = true;
    }
    return skill_cost_table[level];
}

unsigned int skill_exp_needed(int lev, skill_type sk, species_type sp)
{
    ASSERT_RANGE(lev, 0, MAX_SKILL_LEVEL + 1);
    return _get_skill_cost_for(lev) * species_apt_factor(sk, sp);
}

int species_apt(skill_type skill, species_type species)
{
    static bool spec_skills_initialised = false;

    if (skill >= NUM_SKILLS)
        return UNUSABLE_SKILL;
    if (!spec_skills_initialised)
    {
        // Setup sentinel values to find errors more easily.
        const int sentinel = -20; // this gives cost 3200
        for (int sp = 0; sp < NUM_SPECIES; ++sp)
            for (int sk = 0; sk < NUM_SKILLS; ++sk)
                _spec_skills[sp][sk] = sentinel;
        for (const species_skill_aptitude &ssa : species_skill_aptitudes)
        {
            ASSERT(_spec_skills[ssa.species][ssa.skill] == sentinel);
            _spec_skills[ssa.species][ssa.skill] = ssa.aptitude;
        }
        spec_skills_initialised = true;
    }

    return max(UNUSABLE_SKILL, _spec_skills[species][skill]
                               - you.get_mutation_level(MUT_UNSKILLED));
}

float species_apt_factor(skill_type sk, species_type sp)
{
    return apt_to_factor(species_apt(sk, sp));
}

vector<skill_type> get_crosstrain_skills(skill_type sk)
{
    // Gnolls do not have crosstraining.
    if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        return {};

    switch (sk)
    {
    case SK_SHORT_BLADES:
        return { SK_LONG_BLADES };
    case SK_LONG_BLADES:
        return { SK_SHORT_BLADES };
    case SK_AXES:
    case SK_STAVES:
        return { SK_POLEARMS, SK_MACES_FLAILS };
    case SK_MACES_FLAILS:
    case SK_POLEARMS:
        return { SK_AXES, SK_STAVES };
    default:
        return {};
    }
}

/**
 * Calculate the current crosstraining bonus for skill `sk`, in skill points.
 */
int get_crosstrain_points(skill_type sk)
{
    int points = 0;
    for (skill_type cross : get_crosstrain_skills(sk))
        points += you.skill_points[cross] * 2 / 5;
    return points;

}

void dump_skills(string &text)
{
    for (uint8_t i = 0; i < NUM_SKILLS; i++)
    {
        int real = you.skill((skill_type)i, 10, true);
        int cur  = you.skill((skill_type)i, 10);
        if (real > 0 || (!you.auto_training && you.train[i] > 0))
        {
            text += make_stringf(" %c Level %.*f%s %s\n",
                                 real == 270       ? 'O' :
                                 is_useless_skill((skill_type) i) ? ' ' :
                                 you.train[i] == 2 ? '*' :
                                 you.train[i]      ? '+' :
                                                     '-',
                                 real == 270 ? 0 : 1,
                                 real * 0.1,
                                 real != cur
                                     ? make_stringf("(%.*f)",
                                           cur == 270 ? 0 : 1,
                                           cur * 0.1).c_str()
                                     : "",
                                 skill_name(static_cast<skill_type>(i)));
        }
    }
}

skill_state::skill_state() :
        auto_training(true), skill_points_available(0), saved(false)
{
}

void skill_state::save()
{
    skills              = you.skills;
    train               = you.train;
    training            = you.training;
    skill_points        = you.skill_points;
    training_targets    = you.training_targets;
    base_training_targets = you.base_training_targets;
    skill_order         = you.skill_order;
    auto_training       = you.auto_training;
    skill_points_available = you.skill_points_available;
    skill_manual_points = you.skill_manual_points;
    for (int i = 0; i < NUM_SKILLS; i++)
    {
        real_skills[i] = you.skill((skill_type)i, 10, true);
        changed_skills[i] = you.skill((skill_type)i, 10);
    }
    saved = true;
}

bool skill_state::state_saved() const
{
    return saved;
}

void skill_state::restore_levels()
{
    you.skills                      = skills;
    you.skill_points                = skill_points;
    you.skill_order                 = skill_order;
    you.skill_points_available      = skill_points_available;
    you.skill_manual_points         = skill_manual_points;
}

void skill_state::restore_training()
{
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
    {
        // Don't resume training if it's impossible or a target was met
        // after our backup was made.
        if (you.skills[sk] < MAX_SKILL_LEVEL)
        {
            you.train[sk] = train[sk];
            you.training_targets[sk] = training_targets[sk];
            you.base_training_targets[sk] = base_training_targets[sk];
        }
    }

    you.auto_training               = auto_training;
    reset_training();
    check_training_targets();
}

static bool _needs_experience_potion_menu()
{
    if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
        return false;
    // Normal training for djinn can leave skill points unspent, but it
    // shouldn't be more than 100
    if (you.has_mutation(MUT_INNATE_CASTER))
        return you.skill_points_available > 100;
    // Pretty arbitrary
    return you.skill_points_available >= 10;
}

// Sanitize skills after an upgrade, racechange, etc.
void fixup_skills()
{
    for (skill_type sk = SK_FIRST_SKILL; sk < NUM_SKILLS; ++sk)
    {
        // Skills we innately can't train should be zeroed, god-hated
        // ones should not be trained.
        if (is_useless_skill(sk, false))
            you.skill_points[sk] = 0;
        if (is_useless_skill(sk))
        {
            // gnolls have everything existent enabled, so that the
            // training percentage is calculated correctly. (Useless
            // skills still won't be trained for them.)
            if (you.has_mutation(MUT_DISTRIBUTED_TRAINING)
                && !is_removed_skill(sk))
            {
                you.train[sk] = TRAINING_ENABLED;
            }
            else
                you.train[sk] = TRAINING_DISABLED;
        }
        else if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
            you.train[sk] = TRAINING_ENABLED;
        you.skill_points[sk] = min(you.skill_points[sk],
                                   skill_exp_needed(MAX_SKILL_LEVEL, sk));
        check_skill_level_change(sk);
    }
    reset_training();

    if (_needs_experience_potion_menu())
        skill_menu(SKMF_EXPERIENCE);

    check_training_targets();
}

/** Can the player enable training for this skill?
 *
 * @param sk The skill to check.
 * @returns True if the skill can be enabled for training, false otherwise.
 */
bool can_enable_skill(skill_type sk)
{
    // TODO: should this check you.skill_points or you.skills?
    return !you.has_mutation(MUT_DISTRIBUTED_TRAINING)
       && you.skills[sk] < MAX_SKILL_LEVEL
       && !is_useless_skill(sk);
}

void set_training_status(skill_type sk, training_status st)
{
    if (you.has_mutation(MUT_INNATE_CASTER) && is_magic_skill(sk))
        set_magic_training(st);
    else
        you.train[sk] = st;
}

void set_magic_training(training_status st)
{
    for (skill_type sk = SK_SPELLCASTING; sk <= SK_LAST_MAGIC; ++sk)
    {
        if (is_removed_skill(sk))
            continue;
        if (st != TRAINING_DISABLED && you.skills[sk] >= MAX_SKILL_LEVEL)
            continue;
        you.train[sk] = you.train_alt[sk] = st;
    }
}
