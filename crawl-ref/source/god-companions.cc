/**
 * @file
 * @brief Tracking permallies granted by Yred and Beogh.
**/

#include "AppHdr.h"

#include "god-companions.h"

#include <algorithm>

#include "ability.h"
#include "act-iter.h"
#include "attitude-change.h"
#include "branch.h"
#include "cloud.h"
#include "coordit.h"
#include "dactions.h"
#include "database.h"
#include "delay.h"
#include "dgn-overview.h"
#include "env.h"
#include "fight.h"
#include "files.h"
#include "fineff.h"
#include "ghost.h"
#include "items.h"
#include "macro.h"
#include "message.h"
#include "mon-death.h"
#include "mon-gear.h"
#include "mon-pathfind.h"
#include "mon-place.h"
#include "mon-speak.h"
#include "mon-util.h"
#include "notes.h"
#include "prompt.h"
#include "religion.h"
#include "spl-other.h"
#include "stringutil.h"
#include "tag-version.h"
#include "terrain.h"
#include "tilepick.h"

map<mid_t, companion> companion_list;

companion::companion(const monster& m)
    : mons(follower(m)), level(level_id::current()), timestamp(you.elapsed_time)
{
}

void init_companions()
{
    companion_list.clear();
    apostles.clear();
}

void add_companion(monster* mons)
{
    ASSERT(mons->alive());
    remove_unique_annotation(mons);
    companion_list[mons->mid] = companion(*mons);
}

void remove_companion(monster* mons)
{
    set_unique_annotation(mons);
    companion_list.erase(mons->mid);
}

void remove_bound_soul_companion()
{
    for (auto &entry : companion_list)
    {
        monster* mons = monster_by_mid(entry.first);
        if (!mons)
            mons = &entry.second.mons.mons;
        if (mons->type == MONS_BOUND_SOUL)
        {
            mprf("%s is freed.", mons->name(DESC_THE, true).c_str());
            remove_companion(mons);
            return;
        }
    }
}

void remove_all_companions(god_type god)
{
    for (auto i = companion_list.begin(); i != companion_list.end();)
    {
        monster* mons = monster_by_mid(i->first);
        if (!mons)
            mons = &i->second.mons.mons;
        if (mons_is_god_gift(*mons, god))
            companion_list.erase(i++);
        else
            ++i;
    }

    // Cleanup apostle data structures on god abandonment
    if (god == GOD_BEOGH)
        apostles.clear();
}

void move_companion_to(const monster* mons, const level_id lid)
{
    // If it's taking stairs, that means the player is heading ahead of it,
    // so we shouldn't relocate the monster until it actually arrives
    // (or we can clone things on the other end)
    if (!(mons->flags & MF_TAKING_STAIRS))
    {
        companion_list[mons->mid].level = lid;
        companion_list[mons->mid].mons = follower(*mons);
        companion_list[mons->mid].timestamp = you.elapsed_time;
    }
}

void update_companions()
{
    for (auto &entry : companion_list)
    {
        monster* mons = monster_by_mid(entry.first);
        if (mons)
        {
            if (mons->is_divine_companion())
            {
                ASSERT(mons->alive());
                entry.second.mons = follower(*mons);
                entry.second.timestamp = you.elapsed_time;
            }
        }
    }
}

/**
 * Attempt to recall an ally from offlevel.
 *
 * @param mid   The ID of the monster to be recalled.
 * @return      Whether the monster was successfully recalled onto the level.
 * Note that the monster may not still be alive or onlevel, due to shafts, etc,
 * but they were here at least briefly!
 */
bool recall_offlevel_ally(mid_t mid)
{
    if (!companion_is_elsewhere(mid, true))
        return false;

    companion* comp = &companion_list[mid];
    monster* mons = comp->mons.place(true);
    if (!mons)
        return false;

    // The monster is now on this level
    remove_monster_from_transit(comp->level, mid);
    comp->level = level_id::current();
    simple_monster_message(*mons, " is recalled.");

    // Now that the monster is onlevel, we can safely apply traps to it.
    mons->trigger_movement_effects(MV_TRANSLOCATION);
    // check if it was killed/shafted by a trap...
    if (!mons->alive())
        return true; // still successfully recalled!

    // Catch up time for off-level monsters
    // (Suppress messages so that we don't get expiry messages for things that
    // supposedly wore off ages ago)
    {
        msg::suppress msg;

        int time = you.elapsed_time - comp->timestamp;
        mons->heal(div_rand_round(time * mons->off_level_regen_rate(), 1000));
        mons->timeout_enchantments(time);
    }
    recall_orders(mons);

    return true;
}

bool companion_is_elsewhere(mid_t mid, bool must_exist)
{
    if (companion_list.count(mid))
    {
        // They're definitely not here
        if (companion_list[mid].level != level_id::current())
            return true;

        // The companion list says they're on our current floor, but we still
        // need to double-check, as there are a few ways that they can still
        // not be where they should be. (eg: all of Pandemonium is considered
        // a single floor, and the Abyss can eat our companions without notice)
        if (!monster_by_mid(mid))
        {
            // Mark them as being on a non-existent floor, for the future.
            // (This also lets inter-level recall pull them back again)
            companion_list[mid].level = level_id();
            return true;
        }

        return false;
    }

    return !must_exist;
}

void wizard_list_companions()
{
    if (companion_list.size() == 0)
    {
        mpr("You have no companions.");
        return;
    }

    for (auto &entry : companion_list)
    {
        companion &comp = entry.second;
        monster &mon = comp.mons.mons;
        mprf("%s (%d)(%s:%d)", mon.name(DESC_PLAIN, true).c_str(), mon.mid,
             branches[comp.level.branch].abbrevname, comp.level.depth);
    }
}

// Returns true if all divine companions the player has are currently adjacent to them.
bool companions_are_adjacent()
{
    for (auto &entry : companion_list)
    {
        if (const monster* mon = monster_by_mid(entry.first))
        {
            if (!adjacent(mon->pos(), you.pos()))
                return false;
        }
        else if (companion_is_elsewhere(entry.first, true))
            return false;
    }

    return true;
}

/**
 * Returns the mid of the current ancestor granted by Hepliaklqana, if any. If none
 * exists, returns MID_NOBODY.
 *
 * The ancestor is *not* guaranteed to be on-level, even if it exists; check
 * the companion_list before doing anything rash!
 *
 * @return  The mid_t of the player's ancestor, or MID_NOBODY if none exists.
 */
mid_t hepliaklqana_ancestor()
{
    for (auto &entry : companion_list)
        if (mons_is_hepliaklqana_ancestor(entry.second.mons.mons.type))
            return entry.first;
    return MID_NOBODY;
}

/**
 * Returns the a pointer to the current ancestor granted by Hepliaklqana, if
 * any. If none exists, returns null.
 *
 * The ancestor is *not* guaranteed to be on-level, even if it exists; check
 * the companion_list before doing anything rash!
 *
 * @return  The player's ancestor, or nullptr if none exists.
 */
monster* hepliaklqana_ancestor_mon()
{
    const mid_t ancestor_mid = hepliaklqana_ancestor();
    if (ancestor_mid == MID_NOBODY)
        return nullptr;

    monster* ancestor = monster_by_mid(ancestor_mid);
    if (ancestor)
        return ancestor;

    for (auto &entry : companion_list)
        if (mons_is_hepliaklqana_ancestor(entry.second.mons.mons.type))
            return &entry.second.mons.mons;
    // should never reach this...
    return nullptr;
}

/**
 * @return true if the Hepliaklqana ancestor is at full HP and the player can
 * see this, or if the ancestor is out of sight or does not exist.
 */
bool ancestor_full_hp()
{
    if (you.religion == GOD_HEPLIAKLQANA)
    {
        monster* ancestor = monster_by_mid(hepliaklqana_ancestor());
        if (ancestor == nullptr)
            return true;
        return !you.can_see(*ancestor)
            || ancestor->hit_points == ancestor->max_hit_points;
    }
    return true;
}

#if TAG_MAJOR_VERSION == 34
// A temporary routine to clean up some references to invalid companions and
// prevent crashes on load. Should be unnecessary once the cloning bugs that
// allow the creation of these invalid companions are fully mopped up
void fixup_bad_companions()
{
    for (auto i = companion_list.begin(); i != companion_list.end();)
    {
        if (invalid_monster_type(i->second.mons.mons.type))
            companion_list.erase(i++);
        else
            ++i;
    }
}

bool maybe_bad_priest_monster(const monster &mons)
{
    // prior to e6d7efa92cb0, if a follower got polymorphed to a form that
    // satisfied is_priest, its god got cleared. This resulted in Beogh
    // followers potentially getting cloned on level load, resulting in
    // duplicate mids or a corrupted mid cache depending on ordering. This is
    // now fixed up in tag_read_level_load.
    return mons.alive() && mons.base_attitude == ATT_FRIENDLY
                        && mons.god == GOD_NAMELESS;
}

void fixup_bad_priest_monster(monster &mons)
{
    if (!maybe_bad_priest_monster(mons))
        return;
    mprf(MSGCH_ERROR, "Removing corrupted ex-follower from level: %s.",
                                            mons.full_name(DESC_PLAIN).c_str());
    monster_die(mons, KILL_RESET, -1, true);
}
#endif

// Apostle 0 is not yet recruited
const int FIRST_RECRUITED_APOSTLE = 1;
vector<apostle_data> apostles;

apostle_data::apostle_data(const monster& m) : state(STATE_ALIVE),
    corpse_location(level_id::current()), vengeance_bonus(0)
{
    apostle = follower(m);
}

monster* apostle_data::restore()
{
    state = STATE_ALIVE;
    vengeance_bonus = 0;
    monster* ret = apostle.place(true);

    if (ret)
        add_companion(ret);
    return ret;
}

static void _remove_offlevel_companion(mid_t mid)
{
    level_excursion le;

    // Level excursions to these are not necessarily safe, and generally we can
    // assume that the player cannot return to here outside of wizmode anyway.
    if (!is_connected_branch(companion_list[mid].level))
        return;

    le.go_to(companion_list[mid].level);
    monster* dist_real = monster_by_mid(mid);
    remove_companion(dist_real);
    monster_die(*dist_real, KILL_RESET, -1, true);
}


void beogh_do_ostracism()
{
    mprf(MSGCH_GOD, "Beogh sends your followers elsewhere.");
    for (unsigned int i = FIRST_RECRUITED_APOSTLE; i < apostles.size(); ++i)
    {
        if (apostles[i].state == STATE_ALIVE)
        {
            apostles[i].state = STATE_ABANDONED;

            const mid_t mid = apostles[i].apostle.mons.mid;
            if (companion_is_elsewhere(mid))
                _remove_offlevel_companion(mid);
            else
            {
                monster* real = monster_by_mid(mid);
                remove_companion(real);
                monster_die(*real, KILL_RESET, -1, true);
            }
        }
    }
}

void beogh_end_ostracism()
{
    // XXX: It's kind of ugly to wrap this in the resurrection function, but
    // the process of restoring dead apostles is kind of complicated...
    schedule_beogh_resurrection_fineff(true);
}

static int _apostle_challenge_piety_needed()
{
    // Make the first few trials happen more quickly, so the player can get a
    // minimal number of followers. Slow them down over time.
    return 25
     + (min(static_cast<short>(4), you.num_current_gifts[you.religion]) * 12)
     + (min(static_cast<short>(10), you.num_total_gifts[you.religion]) * 4);
}

// Try to find a suitable spot to place a hostile apostle and their band.
// We consider 'suitable' to be something a little bit out of sight of the player,
// with enough room to place multiple land monsters, and which has land
// connectivity with the player's current position.
//
// This function is deliberately not exhaustive. If the player is near
// disconnected areas, to avoid performing pathological pathfinding many, many
// times, we simply pick a handful of random spots to test. If none are valid,
// we reschedule the apostle creation for a later turn, in the hope that the
// player's surroundings are more agreeable by that point.
static coord_def _find_suitable_apostle_pos()
{
    int tries_left = 5;
    for (distance_iterator di(you.pos(), true, true, 17); di && tries_left > 0; ++di)
    {
        if (grid_distance(you.pos(), *di) < 12
            || !feat_has_solid_floor(env.grid(*di))
            || actor_at(*di))
        {
            continue;
        }

        // We're at least marginally viable, so let's try the more expensive checks
        tries_left -= 1;

        // Test if there's room for our band
        int space_found = 0;
        for (radius_iterator ri(*di, LOS_NO_TRANS, true); ri; ++ri)
        {
            if (feat_has_solid_floor(env.grid(*ri)) && !actor_at(*ri))
                ++space_found;

            if (space_found >=5)
                break;
        }

        // Arbitrary cutoff (some bands are smaller than this, but it should
        // cover 'enough' cases)
        if (space_found < 5)
            continue;

        // Finally, test that we can reach the player from here
        monster_pathfind mp;
        mp.set_range(25);   // Don't search further than this
        if (mp.init_pathfind(*di, you.pos()))
            return *di;
    }

    // No spot found. We can try again later.
    return coord_def(0, 0);
}

static monster* _generate_random_apostle(int pow, int band_pow, coord_def pos)
{
    mgen_data mg(MONS_ORC_APOSTLE, BEH_HOSTILE, pos, MHITYOU, MG_AUTOFOE);
    apostle_type type = random_choose(APOSTLE_WARRIOR,
                                      APOSTLE_WIZARD,
                                      APOSTLE_PRIEST);

    mg.props[APOSTLE_TYPE_KEY] = type;
    mg.props[APOSTLE_POWER_KEY] = pow;

    if (band_pow > 0)
    {
        mg.flags |= MG_PERMIT_BANDS;
        mg.props[APOSTLE_BAND_POWER_KEY] = band_pow;
    }

    return create_monster(mg);
}

// (Maybe) generates a random apostle challenge of the appropriate level,
// spawning it on the current floor (with band), sealing level exits, and
// announcing this to the player.
static bool _try_generate_apostle_challenge(int pow, int band_pow)
{
    coord_def pos = _find_suitable_apostle_pos();

    // If we failed to find a valid spot, try again later
    if (pos.origin())
        return false;

    monster* apostle = _generate_random_apostle(pow, band_pow, pos);

    if (!apostle)
        return false;

    apostle->add_ench(mon_enchant(ENCH_TOUCH_OF_BEOGH, nullptr, INFINITE_DURATION));
    apostle->flags |= (MF_APOSTLE_BAND | MF_HARD_RESET);
    apostle->props[ALWAYS_CORPSE_KEY] = true;

    // Todo: Make sure not to pick the same name as any existing apostle

    string challenge_msg = " speaks to you: ";
    challenge_msg += getSpeakString("Beogh apostle challenge");
    simple_god_message(challenge_msg.c_str());

    you.duration[DUR_BEOGH_DIVINE_CHALLENGE] = 100;

    // This prevents getting another challenge back to back, but does not slow
    // the player's progress towards the next one, otherwise.
    you.gift_timeout += random_range(10, 25);

    you.props[BEOGH_CHALLENGE_PROGRESS_KEY].get_int() -= _apostle_challenge_piety_needed();

    // Tracking for piety 'cost' of new challenges incrementing
    you.num_current_gifts[you.religion]++;
    you.num_total_gifts[you.religion]++;

    // Apostles can always track the player, and their followers will eventually
    // follow them, but this helps them reach their destination a little better.
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->is_band_follower_of(*apostle))
        {
            mi->behaviour = BEH_SEEK;
            mi->foe = MHITYOU;
            mi->target = you.pos();
        }
    }

    return true;
}

static bool _is_invalid_challenge_level()
{
    // No Abyss/Pan/Portals/Zot or on rune floors (banning the player from
    // retreating or stairdancing there seems too mean)
    return !is_connected_branch(level_id::current())
           || player_in_branch(BRANCH_TEMPLE)
           || player_in_branch(BRANCH_DUNGEON)
              && you.depth < 6
           || player_in_branch(BRANCH_ZOT)
              && you.depth == 5;
}

// Try to avoid locking the player into an apostle challenge if they're already
// in a rough situation. This is very approximate and obviously can't catch
// every combination of bad circumstance, but should at least help.
static bool _is_bad_moment_for_challenge()
{
    // Make the injury requirement more lenient at lower xl.
    // (Scaling from requiring 80% of max at xl 0 to 50% by xl 27)
    const int threshold = 80 - (you.experience_level * 30 / 27);

    if (you.hp < you.hp_max * threshold / 100
        || player_stair_delay()
        || player_on_orb_run()
        || get_tension() > 40)
    {
        return true;
    }

    return false;
}

// Check if the player is eligable to receive an apostle challenge, and then
// attempt to generate one if they are. (Called every ~10-30 turns)
bool maybe_generate_apostle_challenge()
{
    if (you.religion != GOD_BEOGH || player_under_penance(GOD_BEOGH)
        || you.piety() < piety_breakpoint(2)
        || you.duration[DUR_BEOGH_DIVINE_CHALLENGE]
        || you.gift_timeout
        || _is_invalid_challenge_level()
        || you.props[BEOGH_CHALLENGE_PROGRESS_KEY].get_int()
           < _apostle_challenge_piety_needed()
        || _is_bad_moment_for_challenge())
    {
        return false;
    }

    // Mostly based on number of apostles you've fought, but capped by xl
    int pow_cap = div_rand_round((max(1, you.experience_level - 7)) * 12, 22) * 10;
    int base_pow = 10 + min(static_cast<int>(you.num_total_gifts[GOD_BEOGH]), 13) * 5;

    // Guaranteed no band for the first 2 apostles.
    int band_pow = you.num_total_gifts[GOD_BEOGH] < 3 ? 0 : base_pow;

    if (you.num_total_gifts[GOD_BEOGH] > 2)
    {
        // Apostle power will never be lower than base level, but there are
        // several rolls to get higher.
        if (one_chance_in(4))
            base_pow += random_range(5, 10);
        if (one_chance_in(3))
            base_pow += random2avg(div_rand_round(base_pow, 2), 2);
    }

    base_pow = min(pow_cap, base_pow);

    return _try_generate_apostle_challenge(base_pow, band_pow);
}

void flee_apostle_challenge()
{
    mprf(MSGCH_GOD, "Beogh is disappointed with your cowardice.");
    mprf(MSGCH_GOD, "\"Reflect upon your actions, mortal!\"");
    dock_piety(0, 15, true);

    // Remove the apostle (and its band)
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->flags & MF_APOSTLE_BAND)
            monster_die(**mi, KILL_RESET, NON_MONSTER);
    }

    you.duration[DUR_BEOGH_DIVINE_CHALLENGE] = 0;

    take_note(Note(NOTE_FLED_CHALLENGE));
}

void win_apostle_challenge(monster& apostle)
{
    mons_speaks_msg(&apostle, getSpeakString("orc_apostle_yield"), MSGCH_TALK);
    you.duration[DUR_BEOGH_DIVINE_CHALLENGE] = 0;

    apostle.del_ench(ENCH_TOUCH_OF_BEOGH);

    // Count as having gotten vengeance, even though the target isn't 'dead'
    if (apostle.is_vengeance_target())
    {
        apostle.del_ench(ENCH_VENGEANCE_TARGET);
        beogh_progress_vengeance();
    }

    apostle.hit_points = apostle.max_hit_points;
    apostle.timeout_enchantments(10000, true);
    apostle.base_attitude = ATT_GOOD_NEUTRAL;
    mons_att_changed(&apostle);
    apostle.stop_constricting_all();
    apostle.stop_being_constricted();

    // If they were given these by banes, don't allow them to persist indefinitely.
    apostle.del_ench(ENCH_WARDING);
    apostle.del_ench(ENCH_PARADOX_TOUCHED);

    // Don't let the player get XP from killing off apostles with e.g. ?poison
    apostle.flags |= MF_NO_REWARD;

    // Save the recruit's current, healthy state
    if (apostles.size() > 0)
        apostles[0] = apostle_data(apostle);
    else
        apostles.emplace_back(apostle_data(apostle));

    // We have to set this before the message or the ability technically won't
    // exist yet for the player, and thus trying to get its hotkey will be wrong
    you.duration[DUR_BEOGH_CAN_RECRUIT] = random_range(30, 45) * BASELINE_DELAY;

    string msg = make_stringf("Beogh will allow you to induct %s into your service.",
                              apostle.name(DESC_THE, true).c_str());

    // Remind the player how to do this, if they don't already have an apostle
    if (get_num_apostles() == 0)
    {
        msg += make_stringf(" (press <w>%c</w> on the <w>%s</w>bility menu to recruit an apostle)",
                            get_talent(ABIL_BEOGH_RECRUIT_APOSTLE).hotkey,
                            command_to_string(CMD_USE_ABILITY).c_str());
    }

    mprf(MSGCH_GOD, "%s", msg.c_str());

    // Remove the rest of the apostle's band
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->is_band_follower_of(apostle))
        {
            place_cloud(CLOUD_TLOC_ENERGY, mi->pos(), 1 + random2(3), *mi);
            simple_monster_message(**mi, " is recalled by Beogh.");
            monster_die(**mi, KILL_RESET, -1, true);
        }
    }

    // In the rare case the apostle has died over lava, move it somewhere safe.
    // XXX: This is technically not guaranteed to find anywhere to put it, in
    //      which case we leave it where it is. This should be almost impossible
    //      to encounter in practice.
    if (!monster_habitable_grid(&apostle, apostle.pos()))
    {
        coord_def spot;
        if (find_habitable_spot_near(apostle.pos(), MONS_ORC_APOSTLE, LOS_RADIUS, spot))
            apostle.move_to(spot, MV_INTERNAL);
    }
}

void end_beogh_recruit_window()
{
    monster* apostle = monster_by_mid(apostles[0].apostle.mons.mid);
    if (apostle && !mons_is_god_gift(*apostle))
    {
        simple_monster_message(*apostle, " is recalled by the power of Beogh.");
        place_cloud(CLOUD_TLOC_ENERGY, apostle->pos(), 1 + random2(3), apostle);
        monster_die(*apostle, KILL_RESET, -1, true);
    }
}

string get_apostle_name(int slot, bool with_title)
{
    if (slot > static_cast<int>(apostles.size()) - 1)
        return "Buggy Apostle";

    const monster& apostle = apostles[slot].apostle.mons;
    string name = apostle.name(DESC_PLAIN, true);
    if (with_title)
        name += ", " + apostle_type_names[apostle.props[APOSTLE_TYPE_KEY].get_int()];

    return name;
}

void beogh_recruit_apostle()
{
    monster* real = monster_by_mid(apostles[0].apostle.mons.mid);

    string msg;

    // The apostle we want to recruit is still around on this floor
    if (real && real->alive())
    {
        // Recall them back into our sight, if we can
        if (!you.can_see(*real))
        {
            if (try_recall(real->mid))
                msg += "Beogh recalls " + real->name(DESC_THE, true) + " to your side and ";
        }
    }
    // Apostle died before we could recruit them
    else
    {
        real = apostles[0].restore();
        msg += "Beogh breathes life back into " + real->name(DESC_THE, true) + " and ";
    }

    if (msg.length() > 0)
        msg += "you anoint " + real->pronoun(PRONOUN_OBJECTIVE) + " with ash and charcoal and welcome " + real->pronoun(PRONOUN_OBJECTIVE) + " as a companion.";
    else
        msg += "You anoint " + real->name(DESC_THE, true) + " with ash and charcoal and welcome " + real->pronoun(PRONOUN_OBJECTIVE) + " as a companion.";

    mpr(msg.c_str());

    // Now actually convert and save the apostle
    real->hit_points = real->max_hit_points;
    real->timeout_enchantments();
    real->flags &= ~MF_APOSTLE_BAND;
    real->base_attitude = ATT_FRIENDLY;
    mons_make_god_gift(*real, GOD_BEOGH);
    mons_att_changed(real);

    // Make the apostle stop wandering around and head back to you.
    real->foe = MHITYOU;
    real->behaviour = BEH_SEEK;
    real->patrol_point.reset();

    add_companion(real);

    apostles.emplace_back(apostle_data(*real));

    you.duration[DUR_BEOGH_CAN_RECRUIT] = 0;

    take_note(Note(NOTE_RECRUITED_APOSTLE, 0, 0, real->name(DESC_THE, true),
                   apostle_type_names[real->props[APOSTLE_TYPE_KEY].get_int()]));
}

static void _cleanup_apostle_corpse(int slot)
{
    level_id floor = apostles[slot].corpse_location;

    if (!floor.is_valid() || !is_connected_branch(floor))
        return;

    level_excursion le;
    if (floor != level_id::current())
        le.go_to(floor);

    mid_t mid = apostles[slot].apostle.mons.mid;
    for (int j = 0; j < MAX_ITEMS; ++j)
    {
        if (env.item[j].base_type != OBJ_CORPSES
            || !env.item[j].props.exists(CORPSE_MID_KEY))
        {
            continue;
        }

        if (static_cast<mid_t>(env.item[j].props[CORPSE_MID_KEY].get_int()) == mid)
            destroy_item(j);
    }
}

void beogh_dismiss_apostle(int slot)
{
    ASSERT(slot > 0 && slot < 4);

    const string name = apostles[slot].apostle.mons.name(DESC_THE, true);
    if (!yesno(make_stringf("Really dismiss %s?", name.c_str()).c_str(), false, 'n'))
    {
        canned_msg(MSG_OK);
        return;
    }

    mprf("You release %s from your service.", name.c_str());

    // Remove our follower monster (if they are elsewhere, use an excursion to
    // remove them immediately.)
    mid_t mid = apostles[slot].apostle.mons.mid;
    if (companion_is_elsewhere(mid, true)
        && is_connected_branch(companion_list[mid].level))
    {
        level_excursion le;
        le.go_to(companion_list[mid].level);
        monster* dist_real = monster_by_mid(mid);

        // While this should almost always find the original,let's double-check.
        if (dist_real)
        {
            remove_companion(dist_real);
            monster_die(*dist_real, KILL_RESET, -1, true);
        }
    }
    else
    {
        monster* real = monster_by_mid(mid);
        if (real)
        {
            if (you.can_see(*real))
            {
                mons_speaks_msg(real, getSpeakString("orc_apostle_dismissed"), MSGCH_TALK);
                place_cloud(CLOUD_TLOC_ENERGY, real->pos(), 1 + random2(3), real);
            }
            remove_companion(real);
            monster_die(*real, KILL_RESET, -1, true);
        }
        // This is likely because our apostle is in a disconnected branch that
        // the player is not in. We still need to manually erase them from the
        // companion list, otherwise they will still be recallable and this can
        // cause other crashes because their apostle data has been deleted.
        else
            companion_list.erase(mid);
    }

    _cleanup_apostle_corpse(slot);

    // Then remove their stored copy
    apostles.erase(apostles.begin() + slot);
}

static int _get_num_dead_apostles()
{
    int num_dead = 0;
    for (unsigned int i = FIRST_RECRUITED_APOSTLE; i < apostles.size(); ++i)
    {
        if (apostles[i].state == STATE_DEAD || apostles[i].state == STATE_BANISHED)
            ++num_dead;
    }

    return num_dead;
}

// Calculate cost based on how many of our apostles are already dead, capped at
// a certain value.
static int _get_apostle_revival_cost()
{
    // Apostles cost 60, 50, 40 piety each. No more than 150 piety cost total
    // (required so that repeatedly replacing dead apostles with new recruits
    // doesn't result in a spiral where you can never revive anyone.)
    int amount = 60 - (_get_num_dead_apostles() * 10);
    if (you.props.exists(BEOGH_RES_PIETY_NEEDED_KEY))
        amount = min(amount, 150 - you.props[BEOGH_RES_PIETY_NEEDED_KEY].get_int());

    return amount;
}

static apostle_data& _get_saved_apostle(const monster& apostle)
{
    for (unsigned int i = FIRST_RECRUITED_APOSTLE; i < apostles.size(); ++i)
    {
        if (apostles[i].apostle.mons.mid == apostle.mid)
            return apostles[i];
    }

    // Should be impossible to reach here unless we did something wrong
    die("apostle %s not found", apostle.name(DESC_THE).c_str());
}

int get_num_apostles()
{
    // Shifted by 1 because the 0th apostle is not yet recruited
    // capped at 0 since it might not have been populated yet
    return max(0, static_cast<int>(apostles.size()) - 1);
}

bool beogh_apostle_is_alive(int slot)
{
    if (slot > static_cast<int>(apostles.size()))
        return false;

    return apostles[slot].state != STATE_DEAD;
}

// Returns whether a given apostle has a name that does not appear among any of
// the apostles the player currently has.
bool apostle_has_unique_name(const monster& apostle)
{
    for (unsigned int i = FIRST_RECRUITED_APOSTLE; i < apostles.size(); ++i)
    {
        if (apostles[i].apostle.mons.name(DESC_PLAIN, true)
            == apostle.name(DESC_PLAIN, true))
        {
            return false;
        }
    }

    return true;
}

void beogh_swear_vengeance(const monster& apostle)
{
    bool new_targets = false;

    // To keep track of which monsters correspond to which period of avenging
    // (so that off-level things can be cleaned up properly when starting and
    // ending vengeance periods repeatedly)
    int vengeance_num = you.props[BEOGH_VENGEANCE_NUM_KEY].get_int();
    for (radius_iterator ri(apostle.pos(), LOS_NO_TRANS, true); ri; ++ri)
    {
        monster* mon = monster_at(*ri);
        if (mon && !mon->wont_attack() && !mon->is_firewood()
            // This isn't redundant with wont_attack here, but additionally
            // prevents marking frenzied apostles
            && mon->base_attitude != ATT_FRIENDLY
            && !mon->is_summoned() && !mon->is_peripheral()
            && !mon->is_vengeance_target())
        {
            you.duration[DUR_BEOGH_SEEKING_VENGEANCE] += 1;
            mon->del_ench(ENCH_VENGEANCE_TARGET);
            mon->add_ench(mon_enchant(ENCH_VENGEANCE_TARGET, &you, INFINITE_DURATION, vengeance_num));
            mon->patrol_point = apostle.pos();
            new_targets = true;
        }
    }

    if (new_targets)
        mprf(MSGCH_DURATION, "You swear to avenge %s death!", apostle.name(DESC_ITS, true).c_str());

    apostle_data& a = _get_saved_apostle(apostle);
    a.state = STATE_DEAD;
    a.corpse_location = level_id::current();

    // Calculate how much additional piety it should cost to resurrect this follower.
    const int cost = _get_apostle_revival_cost();
    you.props[BEOGH_RES_PIETY_NEEDED_KEY].get_int() += cost;

    // If an apostle dies with no visible enemy to mark, and you are not already
    // avenging a different dead, give the bonus progress immediately (otherwise
    // the player may never receive it)
    if (you.duration[DUR_BEOGH_SEEKING_VENGEANCE])
        a.vengeance_bonus = cost * 2 / 3;
    else
        you.props[BEOGH_RES_PIETY_GAINED_KEY].get_int() += (cost * 2 / 3);
}

void beogh_follower_banished(monster& apostle)
{
    // Don't swear vengeance when this happens, and set a smaller randomized piety
    // revival counter instead, additionally marking this follower as banished.
    you.props[BEOGH_RES_PIETY_NEEDED_KEY].get_int() += random_range(10, 30);
    if (you.props[BEOGH_RES_PIETY_NEEDED_KEY].get_int() > 150)
        you.props[BEOGH_RES_PIETY_NEEDED_KEY] = 150;

    _get_saved_apostle(apostle).state = STATE_BANISHED;
    remove_companion(&apostle);
}

void beogh_end_vengeance()
{
    if (!you.duration[DUR_BEOGH_SEEKING_VENGEANCE])
        return;

    you.duration[DUR_BEOGH_SEEKING_VENGEANCE] = 0;
    // Mark any current vengeance targets as invalid
    you.props[BEOGH_VENGEANCE_NUM_KEY].get_int() += 1;
    // Make sure any monsters that were seeking vengeance have their
    // patrol_point reset
    add_daction(DACT_BEOGH_VENGEANCE_CLEANUP);
}

void beogh_progress_vengeance()
{
    ASSERT(you.duration[DUR_BEOGH_SEEKING_VENGEANCE]);
    you.duration[DUR_BEOGH_SEEKING_VENGEANCE] -= 1;
    if (you.duration[DUR_BEOGH_SEEKING_VENGEANCE] == 0)
    {
        mprf(MSGCH_DURATION, "You feel as though your fallen companions have been avenged.");

        // This cleanup should usually be unnecessary, since we are only supposed
        // to end when we've killed EVERY marked target, but slime creature
        // splitting (and probably some other methods of cloning) can result in
        // more monsters being marked in total than were marked originally,
        // and subsequently killing one of them will assert.
        beogh_end_vengeance();

        // Calculate total vengeance bonus and apply it
        int bonus = 0;
        for (unsigned int i = 0; i < apostles.size(); ++i)
        {
            bonus += apostles[i].vengeance_bonus;
            apostles[i].vengeance_bonus = 0;
        }

        you.props[BEOGH_RES_PIETY_GAINED_KEY].get_int() += bonus;
        beogh_progress_resurrection(0);
    }
}

// Increment our progress to the next follower resurrection (if any are dead).
// Called whenever piety is gained and also when revenge is complete
void beogh_progress_resurrection(int amount)
{
    // Nobody's dead
    if (_get_num_dead_apostles() == 0)
        return;

    you.props[BEOGH_RES_PIETY_GAINED_KEY].get_int() += amount;
    if (you.props[BEOGH_RES_PIETY_NEEDED_KEY].get_int()
        <= you.props[BEOGH_RES_PIETY_GAINED_KEY].get_int())
    {
        // This is often triggered via killing monsters, and can cause an
        // excursion before that monster is finished dying. This is needed to
        // avoid the dying monster entering an invalid state.
        schedule_beogh_resurrection_fineff();
    }
}

void beogh_resurrect_followers(bool end_ostracism_only)
{
    vector<int> dead_apostles;
    vector<string> revived_names;
    vector<bool> was_banished;

    for (unsigned int i = FIRST_RECRUITED_APOSTLE; i < apostles.size(); ++i)
    {
        if (apostles[i].state != STATE_ALIVE)
        {
            // If we are merely returning followers after penance, skip any
            // followers who are dead for 'real'.
            if (end_ostracism_only && apostles[i].state != STATE_ABANDONED)
                continue;

            dead_apostles.push_back(i);
            was_banished.push_back(apostles[i].state == STATE_BANISHED);

            if (apostles[i].state == STATE_DEAD)
                revived_names.push_back(apostles[i].apostle.mons.name(DESC_THE, true));
        }
    }

    for (unsigned int i = 0; i < dead_apostles.size(); ++i)
    {
        // Attempt to place our revived apostle next to us. If this fails somehow,
        // they will still be added to the companion list so they can be recalled
        // later.
        monster* apostle = apostles[dead_apostles[i]].restore();
        if (apostle)
        {
            if (was_banished[i])
            {
                // Rough up our poor Abyss escapee
                apostle->hit_points -= random2avg(apostle->max_hit_points - 1, 3);
                if (coinflip())
                    apostle->add_ench(ENCH_WRETCHED);

                simple_monster_message(*apostle,
                                " has fought their way back out of the Abyss!");
                mons_speaks_msg(apostle,
                    getSpeakString("orc_apostle_unbanished"), MSGCH_TALK);
            }
        }
    }

    // The rest of the bookkeeping only applies to real resurrections
    if (end_ostracism_only)
    {
        mprf(MSGCH_GOD, "Your apostles return to your side.");
        return;
    }

    // Now clean up the corpses
    for (unsigned int i = 0; i < dead_apostles.size(); ++i)
    {
        // No corpses to clean up in this case
        if (was_banished[i])
            continue;

        _cleanup_apostle_corpse(dead_apostles[i]);
    }

    if (!revived_names.empty())
    {
        mpr_comma_separated_list("Beogh breathes life back into ", revived_names,
                                " and ", ", ", MSGCH_GOD);
    }

    you.props.erase(BEOGH_RES_PIETY_GAINED_KEY);
    you.props.erase(BEOGH_RES_PIETY_NEEDED_KEY);

    // End vengeance statuses (in case we revived companions without finishing them)
    beogh_end_vengeance();
}

bool tile_has_valid_bfb_corpse(const coord_def pos)
{
    for (stack_iterator si(pos); si; ++si)
    {
        if (si->is_type(OBJ_CORPSES, CORPSE_BODY)
            && si->props.exists(BEOGH_BFB_VALID_KEY))
        {
            return true;
        }
    }

    return false;
}

static const char* _apostle_type_colours[] =
{
    "yellow",
    "magenta",
    "lightcyan"
};

// XXX: Duplicates calculations in melee_attack that are also duplicated in
//      _monster_attacks_description. Sadness.
static int _calc_attack_damage(const monster& apostle)
{
    const item_def* weapon = apostle.weapon();
    return mons_attack_spec(apostle, 0, false).damage
           + brand_adjust_weapon_damage(property(*weapon, PWPN_DAMAGE), weapon->brand, false)
           + weapon->plus;
}

string apostle_short_description(int slot)
{
    apostle_data& apostle_d = apostles[slot];
    monster& apostle = *apostle_d.apostle.peek();
    const apostle_type atype
        = static_cast<apostle_type>(apostle.props[APOSTLE_TYPE_KEY].get_int());

    string status;

    if (slot == 0)
        status = "<green>**Available to recruit**</green>";
    else if (!beogh_apostle_is_alive(slot))
        status = "<lightred>**DEAD**</lightred>";
    else if (apostle_d.state == STATE_BANISHED)
        status = "<magenta>**BANISHED**</magenta>";

    // Make title line
    string str = make_stringf("%s (<%s>%s</%s>)     %s\n",
        apostle.name(DESC_PLAIN, true).c_str(),
        _apostle_type_colours[atype],
        apostle_type_names[atype].c_str(),
        _apostle_type_colours[atype],
        status.c_str());

    // Stat line
    str += make_stringf("HP: %d    AC: %d    Damage:%d (w/weapon)\n",
        apostle.max_hit_points, apostle.armour_class(),
        _calc_attack_damage(apostle));

    string item_str;
    for (unsigned int i = 0; i < NUM_MONSTER_SLOTS; ++i)
    {
        if (apostle.inv[i] != NON_ITEM)
            str += env.item[apostle.inv[i]].name(DESC_PLAIN, false, false, true, false) + "\n";
    }

    string spell_str;
    for (unsigned int i = 0; i < apostle.spells.size(); ++i)
    {
        if (!spell_str.empty())
            spell_str += ", ";
        spell_str += spell_title(apostle.spells[i].spell);
    }

    while (!spell_str.empty())
        str += wordwrap_line(spell_str, 71);

    // Destroyed peeked monster (or we'll keep making copies of their equipment
    // all over the floor's item list)
    apostle.destroy_inventory();
    apostle.reset();

    return str;
}

vector<xom_guardian_data> xom_guardians;

xom_guardian_data::xom_guardian_data(const monster& m) : respawn_timer(0),
    lives_remaining(7)
{
    guardian = follower(m);
}

monster* xom_guardian_data::restore()
{
    monster* ret = guardian.place(true);

    if (ret)
    {
        add_companion(ret);

        if (lives_remaining > 0)
            --lives_remaining;

        respawn_timer = 0;
    }
    return ret;
}

void xom_add_guardian(monster& guardian)
{
    add_companion(&guardian);
    xom_guardian_data data(guardian);
    xom_guardians.push_back(guardian);
}

void xom_check_guardian_revival()
{
    for (xom_guardian_data& data : xom_guardians)
    {
        if (data.respawn_timer > 0
            && you.elapsed_time >= data.respawn_timer)
        {
            monster* guardian = data.restore();
            if (!guardian)
                continue;

            if (data.lives_remaining <= 0)
            {
                const int drain = max(1, guardian->get_experience_level() / 3);
                guardian->add_ench(mon_enchant(ENCH_DRAINED, guardian, INFINITE_DURATION, drain));
                guardian->add_ench(mon_enchant(ENCH_WEAK, guardian, INFINITE_DURATION));
                guardian->add_ench(mon_enchant(ENCH_DIMINISHED_SPELLS, guardian, INFINITE_DURATION));
            }

            string msg = getSpeakString("Xom guardian revive");
            msg = replace_all(msg, "@guardian_name@", guardian->name(DESC_PLAIN).c_str());
            god_speaks(GOD_XOM, msg.c_str());
            god_speaks(GOD_XOM, make_stringf("Xom returns %s to life.", guardian->name(DESC_THE).c_str()).c_str());
        }
    }
}

void xom_guardian_died(monster& mons)
{
    for (xom_guardian_data& data : xom_guardians)
    {
        if (data.guardian.mons.mid == mons.mid)
            data.respawn_timer = you.elapsed_time + random_range(300, 700);
    }
}

void xom_remove_guardians()
{
    for (xom_guardian_data& data : xom_guardians)
        if (data.respawn_timer == 0)
            if (monster* mon = monster_by_mid(data.guardian.mons.mid))
                monster_die(*mon, KILL_RESET, NON_MONSTER);

    xom_guardians.clear();

    remove_all_companions(GOD_XOM);
}

bool mons_is_xom_guardian(const monster& mon)
{
    return (mon.flags & MF_GUARDIAN) && mon.was_created_by(MON_SUMM_XOM_GUARDIAN);
}

monster_type xom_guardian_type()
{
    if (xom_guardians.empty())
        return MONS_NO_MONSTER;

    return xom_guardians[0].guardian.mons.type;
}
