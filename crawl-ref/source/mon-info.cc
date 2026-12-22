/**
 * @file
 * @brief Monster information that may be passed to the user.
 *
 * Used to fill the monster pane and to pass monster info to Lua.
**/

#include "AppHdr.h"

#include "mon-info.h"

#include <algorithm>
#include <sstream>

#include "act-iter.h"
#include "artefact.h"
#include "attack.h"
#include "colour.h"
#include "coordit.h"
#include "english.h"
#include "env.h"
#include "fight.h"
#include "ghost.h"
#include "god-abil.h"
#include "god-passive.h" // passive_t::neutral_slimes
#include "item-prop.h"
#include "item-status-flag-type.h"
#include "items.h" // item_is_unusual
#include "libutil.h"
#include "los.h"
#include "message.h"
#include "mon-abil.h"
#include "mon-behv.h"
#include "mon-book.h"
#include "mon-cast.h"
#include "mon-death.h" // ELVEN_IS_ENERGIZED_KEY
#include "mon-info-flag-name.h"
#include "mon-tentacle.h"
#include "mon-util.h"
#include "nearby-danger.h"
#include "options.h"
#include "religion.h"
#include "shout.h"
#include "skills.h"
#include "spl-book.h"
#include "spl-goditem.h" // dispellable_enchantments
#include "spl-summoning.h"
#include "state.h"
#include "stringutil.h"
#include "tag-version.h"
#ifdef USE_TILE
#include "tilepick.h"
#endif
#include "traps.h"

#define SPELL_HD_KEY "spell_hd"
#define NIGHTVISION_KEY "nightvision"

/// Simple 1:1 mappings between monster enchantments & info flags.
static map<enchant_type, monster_info_flags> trivial_ench_mb_mappings = {
    { ENCH_BERSERK,         MB_BERSERK },
    { ENCH_CORONA,          MB_GLOWING },
    { ENCH_SILVER_CORONA,   MB_GLOWING },
    { ENCH_SLOW,            MB_SLOWED },
    { ENCH_SICK,            MB_SICK },
    { ENCH_FRENZIED,        MB_FRENZIED },
    { ENCH_HASTE,           MB_HASTED },
    { ENCH_MIGHT,           MB_STRONG },
    { ENCH_CONFUSION,       MB_CONFUSED },
    { ENCH_INVIS,           MB_INVISIBLE },
    { ENCH_CHARM,           MB_CHARMED },
    { ENCH_STICKY_FLAME,    MB_BURNING },
    { ENCH_PETRIFIED,       MB_PETRIFIED },
    { ENCH_PETRIFYING,      MB_PETRIFYING },
    { ENCH_LOWERED_WL,      MB_LOWERED_WL },
    { ENCH_SWIFT,           MB_SWIFT },
    { ENCH_SILENCE,         MB_SILENCING },
    { ENCH_PARALYSIS,       MB_PARALYSED },
    { ENCH_SOUL_RIPE,       MB_POSSESSABLE },
    { ENCH_REGENERATION,    MB_REGENERATION },
    { ENCH_STRONG_WILLED,   MB_STRONG_WILLED },
    { ENCH_MIRROR_DAMAGE,   MB_MIRROR_DAMAGE },
    { ENCH_DAZED,           MB_DAZED },
    { ENCH_MUTE,            MB_MUTE },
    { ENCH_BLIND,           MB_BLIND },
    { ENCH_DUMB,            MB_DUMB },
    { ENCH_MAD,             MB_MAD },
    { ENCH_INNER_FLAME,     MB_INNER_FLAME },
    { ENCH_BREATH_WEAPON,   MB_BREATH_WEAPON },
    { ENCH_ROLLING,         MB_ROLLING },
    { ENCH_WRETCHED,        MB_WRETCHED },
    { ENCH_WORD_OF_RECALL,  MB_WORD_OF_RECALL },
    { ENCH_INJURY_BOND,     MB_INJURY_BOND },
    { ENCH_FLAYED,          MB_FLAYED },
    { ENCH_WEAK,            MB_WEAK },
    { ENCH_DIMENSION_ANCHOR, MB_DIMENSION_ANCHOR },
    { ENCH_TOXIC_RADIANCE,  MB_TOXIC_RADIANCE },
    { ENCH_FIRE_VULN,       MB_FIRE_VULN },
    { ENCH_POLAR_VORTEX,         MB_VORTEX },
    { ENCH_POLAR_VORTEX_COOLDOWN, MB_VORTEX_COOLDOWN },
    { ENCH_BARBS,           MB_BARBS },
    { ENCH_POISON_VULN,     MB_POISON_VULN },
    { ENCH_AGILE,           MB_AGILE },
    { ENCH_FROZEN,          MB_FROZEN },
    { ENCH_SIGN_OF_RUIN,    MB_SIGN_OF_RUIN },
    { ENCH_SAP_MAGIC,       MB_SAP_MAGIC },
    { ENCH_CORROSION,       MB_CORROSION },
    { ENCH_DEFLECT_MISSILES,MB_DEFLECT_MSL },
    { ENCH_RESISTANCE,      MB_RESISTANCE },
    { ENCH_HEXED,           MB_HEXED },
    { ENCH_EMPOWERED_SPELLS, MB_EMPOWERED_SPELLS },
    { ENCH_GOZAG_INCITE,    MB_GOZAG_INCITED },
    { ENCH_PAIN_BOND,       MB_PAIN_BOND },
    { ENCH_IDEALISED,       MB_IDEALISED },
    { ENCH_BOUND_SOUL,      MB_BOUND_SOUL },
    { ENCH_INFESTATION,     MB_INFESTATION },
    { ENCH_STILL_WINDS,     MB_STILL_WINDS },
    { ENCH_FLOODED,         MB_FLOODED },
    { ENCH_RING_OF_THUNDER, MB_CLOUD_RING_THUNDER },
    { ENCH_RING_OF_FLAMES,  MB_CLOUD_RING_FLAMES },
    { ENCH_RING_OF_CHAOS,   MB_CLOUD_RING_CHAOS },
    { ENCH_RING_OF_MUTATION,MB_CLOUD_RING_MUTATION },
    { ENCH_RING_OF_FOG,     MB_CLOUD_RING_FOG },
    { ENCH_RING_OF_ICE,     MB_CLOUD_RING_ICE },
    { ENCH_RING_OF_MISERY,  MB_CLOUD_RING_MISERY },
    { ENCH_RING_OF_ACID,    MB_CLOUD_RING_ACID },
    { ENCH_CONCENTRATE_VENOM, MB_CONCENTRATE_VENOM },
    { ENCH_FIRE_CHAMPION,   MB_FIRE_CHAMPION },
    { ENCH_ANTIMAGIC,       MB_ANTIMAGIC },
    { ENCH_ANGUISH,         MB_ANGUISH },
    { ENCH_TP,              MB_TELEPORTING },
    { ENCH_BOUND,           MB_BOUND },
    { ENCH_BULLSEYE_TARGET, MB_BULLSEYE_TARGET },
    { ENCH_VITRIFIED,       MB_VITRIFIED },
    { ENCH_CURSE_OF_AGONY,  MB_CURSE_OF_AGONY },
    { ENCH_TOUCH_OF_BEOGH,  MB_TOUCH_OF_BEOGH },
    { ENCH_VENGEANCE_TARGET, MB_VENGEANCE_TARGET },
    { ENCH_MAGNETISED,      MB_MAGNETISED },
    { ENCH_RIMEBLIGHT,      MB_RIMEBLIGHT },
    { ENCH_ARMED,           MB_ARMED },
    { ENCH_SHADOWLESS,      MB_SHADOWLESS },
    { ENCH_DOUBLED_VIGOUR,  MB_DOUBLED_VIGOUR },
    { ENCH_KINETIC_GRAPNEL, MB_KINETIC_GRAPNEL },
    { ENCH_TEMPERED,        MB_TEMPERED },
    { ENCH_BLINKITIS,       MB_BLINKITIS },
    { ENCH_CHAOS_LACE,      MB_CHAOS_LACE },
    { ENCH_VEXED,           MB_VEXED },
    { ENCH_PYRRHIC_RECOLLECTION, MB_PYRRHIC_RECOLLECTION },
    { ENCH_CLOCKWORK_BEE_CAST, MB_CLOCKWORK_BEE_CAST },
    { ENCH_FIGMENT,         MB_FIGMENT },
    { ENCH_PARADOX_TOUCHED, MB_PARADOX },
    { ENCH_WARDING,         MB_WARDING },
    { ENCH_DIMINISHED_SPELLS, MB_DIMINISHED_SPELLS },
    { ENCH_EXPOSED,         MB_EXPOSED },
    { ENCH_STAMPEDE,        MB_STAMPEDE },
    { ENCH_PHASE_SHIFT,     MB_PHASE_SHIFT },
    { ENCH_DIVINE_SHIELD,   MB_DIVINE_SHIELD },
    { ENCH_HALL_OF_MIRRORS, MB_MAYBE_FAKE },
    { ENCH_OPENING_PORTAL,  MB_OPENING_PORTAL },
};

static monster_info_flags ench_to_mb(const monster& mons, enchant_type ench)
{
    // Suppress silly-looking combinations, even if they're
    // internally valid.
    if (mons.paralysed() && (ench == ENCH_SLOW || ench == ENCH_HASTE
                      || ench == ENCH_SWIFT || ench == ENCH_PETRIFIED))
    {
        return NUM_MB_FLAGS;
    }

    if (ench == ENCH_PETRIFIED && mons.has_ench(ENCH_PETRIFYING))
        return NUM_MB_FLAGS;

    // Don't claim that naturally 'confused' monsters are especially bewildered
    if (ench == ENCH_CONFUSION && mons_class_flag(mons.type, M_CONFUSED))
        return NUM_MB_FLAGS;

    const monster_info_flags *flag = map_find(trivial_ench_mb_mappings, ench);
    if (flag)
        return *flag;

    switch (ench)
    {
    case ENCH_HELD:
        return mons.caught_by() == CAUGHT_WEB ? MB_WEBBED : MB_CAUGHT;
    case ENCH_DRAINED:
        {
            const bool heavily_drained = mons.get_ench(ench).degree
                                         >= mons.get_experience_level() / 2;
            return heavily_drained ? MB_HEAVILY_DRAINED : MB_LIGHTLY_DRAINED;
        }
    case ENCH_SPELL_CHARGED:
        if (mons.get_ench(ench).degree < max_mons_charge(mons.type))
            return MB_PARTIALLY_CHARGED;
        return MB_FULLY_CHARGED;
    case ENCH_POISON:
        if (mons.get_ench(ench).degree == 1)
            return MB_POISONED;
        else if (mons.get_ench(ench).degree < MAX_ENCH_DEGREE_DEFAULT)
            return MB_MORE_POISONED;
        else
            return MB_MAX_POISONED;
    case ENCH_CONTAM:
        return mons.get_ench(ench).degree == 1 ? MB_CONTAM_LIGHT : MB_CONTAM_HEAVY;
    case ENCH_SLOWLY_DYING:
        if (mons.type == MONS_WITHERED_PLANT ||
            mons.type == MONS_PILE_OF_DEBRIS ||
            mons.type == MONS_STACK_OF_SCRAP)
        {
            return MB_CRUMBLING;
        }
        if (mons_class_is_fragile(mons.type))
            return MB_WITHERING;
        return MB_SLOWLY_DYING;
    default:
        return NUM_MB_FLAGS;
    }
}

static bool _blocked_ray(const coord_def &where,
                         dungeon_feature_type* feat = nullptr)
{
    if (exists_ray(you.pos(), where, opc_solid_see)
        || !exists_ray(you.pos(), where, opc_default))
    {
        return false;
    }
    if (feat == nullptr)
        return true;
    *feat = ray_blocker(you.pos(), where);
    return true;
}

static bool _is_public_key(string key)
{
    if (key == HELPLESS_KEY
     || key == "feat_type"
     || key == "glyph"
     || key == DBNAME_KEY
     || key == MONSTER_TILE_KEY
#ifdef USE_TILE
     || key == TILE_NUM_KEY
#endif
     || key == "tile_idx"
     || key == CUSTOM_SPELLS_KEY
     || key == ELVEN_IS_ENERGIZED_KEY
     || key == MUTANT_BEAST_FACETS
     || key == MUTANT_BEAST_TIER
     || key == OBLIVION_HOUND_HOWLED_KEY
     || key == MON_GENDER_KEY
     || key == SEEN_SPELLS_KEY
     || key == KNOWN_MAX_HP_KEY
     || key == VAULT_HD_KEY
     || key == POLY_SET_KEY
     || key == NOBODY_MEMORIES_KEY
     || key == ORIGINAL_TYPE_KEY
     || key == SPLINTERFROST_POWER_KEY
     || key == TREE_POSITION_KEY
     || key == XOM_PAN_LORD_DESC
     || key == SPELL_DMG_OVERRIDE_KEY)
    {
        return true;
    }

    return false;
}

static int quantise(int value, int stepsize)
{
    return value + stepsize - value % stepsize;
}

static void _translate_tentacle_ref(monster_info& mi, const monster* m,
                                    const string &key)
{
    if (!m->props.exists(key))
        return;

    const monster* other = monster_by_mid(m->props[key].get_int());
    if (other)
    {
        coord_def h_pos = other->pos();
        // If the tentacle and the other segment are no longer adjacent
        // (distortion etc.), just treat them as not connected.
        if (adjacent(m->pos(), h_pos)
            && !other->is_derived())
        {
            mi.props[key] = h_pos - m->pos();
        }
    }
}

/// is the given monster_info a hydra, zombie hydra, lerny, etc?
bool monster_info::has_hydra_multi_attack() const
{
    return mons_genus(type) == MONS_HYDRA
           || mons_genus(base_type) == MONS_HYDRA
           || type == MONS_SLYMDRA
           || base_type == MONS_SLYMDRA;
}

monster_info::monster_info(monster_type p_type, monster_type p_base_type)
{
    mb.reset();
    attitude = ATT_HOSTILE;
    pos = coord_def(0, 0);
    mid = MID_NOBODY;

    type = p_type;

    // give 'job' monsters a default race.
    const bool classy_drac = mons_is_draconian_job(type) || type == MONS_TIAMAT;
    base_type = p_base_type != MONS_NO_MONSTER ? p_base_type
                : classy_drac ? MONS_DRACONIAN
                : type;

    _populate_as_generic();

    if (mons_is_unique(type) || mons_is_unique(base_type))
    {
        if (mons_is_the(type) || mons_is_the(base_type))
            mb.set(MB_NAME_THE);
        else
        {
            mb.set(MB_NAME_UNQUALIFIED);
            mb.set(MB_NAME_THE);
        }
    }
}

// Fill out this monster_info as if the monster were any arbitrary example of
// its monster type, rather than a specific monster.
void monster_info::_populate_as_generic()
{
    // Give an appriopriately 'normal' number of heads for the tile of sensed
    // monsters. (Their name won't say how many they have, either way.)
    if (has_hydra_multi_attack())
        num_heads = type == MONS_LERNAEAN_HYDRA ? 27 : 5;
    else
        number = 0;

    _colour = COLOUR_INHERIT;

    holi = mons_class_holiness(type);

    mintel = mons_class_intel(type);

    hd = mons_class_hit_dice(type);
    ac = get_mons_class_ac(type);
    ev = base_ev = get_mons_class_ev(type);
    sh = 0;
    slay = 0;
    mresists = get_mons_class_resists(type);
    wl = mons_class_willpower(type, base_type);
    if (mons_class_sees_invis(type, base_type))
        mb.set(MB_SEE_INVIS);

    can_feel_fear = !(holi & (MH_UNDEAD | MH_NONLIVING));

    if (mons_resists_drowning(type, base_type))
        mb.set(MB_RES_DROWN);
    if (mons_res_blind(type) > 1)
        mb.set(MB_UNBLINDABLE);

    backlit = false;
    umbraed = false;

    mitemuse = mons_class_itemuse(type);

    mbase_speed = mons_class_base_speed(type);
    menergy = mons_class_energy(type);

    if (mons_class_flag(type, M_FLIES) || mons_class_flag(base_type, M_FLIES))
        mb.set(MB_AIRBORNE);

    if (mons_class_wields_two_weapons(type)
        || mons_class_wields_two_weapons(base_type))
    {
        mb.set(MB_TWO_WEAPONS);
    }

    if (!mons_class_can_regenerate(type)
        || !mons_class_can_regenerate(base_type))
    {
        mb.set(MB_NO_REGEN);
    }

    threat = MTHRT_UNDEF;

    dam = MDAM_OKAY;

    fire_blocker = DNGN_UNSEEN;

    // XXX: This isn't accurate even for a generic monster, but it's not easy
    // to consider known sources of ranges like spells without some significant
    // refactoring.
    threat_range = reach_range();

    if (mons_is_pghost(type))
    {
        i_ghost.species = SP_HUMAN;
        i_ghost.job = JOB_WANDERER;
        i_ghost.religion = GOD_NO_GOD;
        i_ghost.best_skill = SK_FIGHTING;
        i_ghost.best_skill_rank = 2;
        i_ghost.xl_rank = 3;
        hd = ghost_rank_to_level(i_ghost.xl_rank);
        i_ghost.ac = 5;
        i_ghost.damage = 5;
        i_ghost.title = "";
    }

    if (mons_is_draconian_job(type))
    {
        ac += get_mons_class_ac(base_type);
        ev += get_mons_class_ev(base_type);
    }

    for (int i = 0; i < MAX_NUM_ATTACKS; ++i)
        attack[i] = get_monster_data(type)->attack[i];

    props.clear();
    // Change this in sync with monster::cloud_immune()
    if (type == MONS_CLOUD_MAGE)
        props[CLOUD_IMMUNE_MB_KEY] = true;

    // At least enough to keep from crashing. TODO: allow specifying these?
    if (type == MONS_MUTANT_BEAST)
    {
        props[MUTANT_BEAST_TIER].get_short() = BT_FIRST;
        for (int i = BF_FIRST; i < NUM_BEAST_FACETS; ++i)
            props[MUTANT_BEAST_FACETS].get_vector().push_back(i);
    }

    client_id = MID_NOBODY;
    summoner_id = MID_NOBODY;
    last_seen_at_turn = -1;
}

static description_level_type _article_for(const actor* a)
{
    // Player gets DESC_A, but that doesn't really matter.
    const monster * const m = a->as_monster();
    return m && m->friendly() ? DESC_YOUR : DESC_A;
}

void monster_info::_add_constriction_info(const monster* m)
{
    // Name of what this monster is directly constricted by, if any
    constrictor_name = "";
    if (m->constricted_type == CONSTRICT_MELEE || m->constricted_type == CONSTRICT_ENTANGLE)
    {
        const actor * const constrictor = actor_by_mid(m->constricted_by);
        ASSERT(constrictor);
        constrictor_name = "constricted by "
                           + constrictor->name(_article_for(constrictor),
                                               true);
    }
    else if (m->constricted_type == CONSTRICT_BVC)
        mb.set(MB_VILE_CLUTCH);
    else if (m->constricted_type == CONSTRICT_ROOTS)
        mb.set(MB_GRASPING_ROOTS);
}

void monster_info::_add_name_info(const monster* m, int milev)
{
    if (mons_is_unique(type) || mons_is_unique(base_type))
    {
        if (mons_is_the(type) || mons_is_the(base_type))
            mb.set(MB_NAME_THE);
        else
        {
            mb.set(MB_NAME_UNQUALIFIED);
            mb.set(MB_NAME_THE);
        }
    }

    mname = m->mname;

    const auto name_flags = m->flags & MF_NAME_MASK;

    if (name_flags == MF_NAME_SUFFIX)
        mb.set(MB_NAME_SUFFIX);
    else if (name_flags == MF_NAME_ADJECTIVE)
        mb.set(MB_NAME_ADJECTIVE);
    else if (name_flags == MF_NAME_REPLACE)
        mb.set(MB_NAME_REPLACE);

    const bool need_name_desc =
        name_flags == MF_NAME_SUFFIX
            || name_flags == MF_NAME_ADJECTIVE
            || (m->flags & MF_NAME_DEFINITE);

    if (!mname.empty()
        && !(m->flags & MF_NAME_DESCRIPTOR)
        && !need_name_desc)
    {
        mb.set(MB_NAME_UNQUALIFIED);
        mb.set(MB_NAME_THE);
    }
    else if (m->flags & MF_NAME_DEFINITE)
        mb.set(MB_NAME_THE);
    if (m->flags & MF_NAME_ZOMBIE)
        mb.set(MB_NAME_ZOMBIE);
    if (m->flags & MF_NAME_SPECIES)
        mb.set(MB_NO_NAME_TAG);

    if (milev <= MILEV_NAME)
    {
        if (mons_class_is_animated_weapon(type))
        {
            if (m->get_defining_object())
                inv[MSLOT_WEAPON].reset(new item_def(*m->get_defining_object()));
            // animated launchers may have a missile too
            if (m->inv[MSLOT_MISSILE] != NON_ITEM)
            {
                inv[MSLOT_MISSILE].reset(new item_def(
                    env.item[m->inv[MSLOT_MISSILE]]));
            }
        }
        else if ((type == MONS_ARMOUR_ECHO || type == MONS_HAUNTED_ARMOUR)
                 && m->get_defining_object())
        {
            inv[MSLOT_ARMOUR].reset(new item_def(*m->get_defining_object()));
        }
    }
}

monster_info::monster_info(const monster* m, int milev)
{
    ASSERT(m); // TODO: change to const monster &mon
    mb.reset();
    attitude = ATT_HOSTILE;
    pos = m->pos();
    mid = m->mid;

    attitude = m->attitude();

    type = m->type;
    base_type = m->base_monster;
    if (base_type == MONS_NO_MONSTER)
        base_type = type;

    number = 0;

    // If this monster is currently hidden to the player, treat it as an
    // arbitrary healthy example of its type.
    if (m->flags & MF_KNOWN_INVISIBLE && !you.can_see(*m))
    {
        mb.set(MB_KNOWN_INVIS);
        _add_name_info(m, milev);

        if (milev <= MILEV_NAME)
            return;

        _populate_as_generic();
        // The constriction status of even invisible monsters is considered known
        // (they're usually being constricted by something visible!)
        _add_constriction_info(m);
        return;
    }

    threat = milev <= MILEV_NAME ? MTHRT_TRIVIAL : mons_threat_level(*m);

    props.clear();
    // CrawlHashTable::begin() const can fail if the hash is empty.
    if (!m->props.empty())
    {
        for (const auto &entry : m->props)
            if (_is_public_key(entry.first))
                props[entry.first] = entry.second;
    }

    // Translate references to tentacles into just their locations
    if (mons_is_tentacle_or_tentacle_segment(type))
    {
        _translate_tentacle_ref(*this, m, INWARDS_KEY);
        _translate_tentacle_ref(*this, m, OUTWARDS_KEY);
    }

    if (type == MONS_SLIME_CREATURE)
        slime_size = m->blob_size;
    else if (type == MONS_BALLISTOMYCETE)
        is_active = !!m->ballisto_activity;
    else if (has_hydra_multi_attack())
        num_heads = m->num_heads;
    else if (type == MONS_SEISMOSAURUS_EGG || type == MONS_CHAOS_BATTLESHAPE)
        number = m->number;
    // others use number for internal information
    else
        number = 0;

    if (type == MONS_BOULDER && m->props.exists(BOULDER_DIRECTION_KEY))
        mb.set(MB_ROLLING);

    _colour = m->colour;

    // We set the summoner for all monsters, as it is needed for some damage
    // displays, but the only mark them as summoned if we should display them
    // as such in the UI.
    summoner_id = m->summoner;
    if (m->is_summoned()
        && !(m->flags & MF_PERSISTS)
        && !m->is_child_monster() && !mons_is_tentacle_segment(m->type)
        && (!m->has_ench(ENCH_PHANTOM_MIRROR) || m->friendly()))
    {
        mb.set(MB_SUMMONED);

        if (m->is_abjurable())
            mb.set(MB_ABJURABLE);
        else
            mb.set(MB_MINION);

        if (m->type == MONS_SPELLSPARK_SERVITOR && m->summoner == MID_PLAYER)
            mb.set(MB_PLAYER_SERVITOR);
    }
    else if ((m->is_unrewarding()
                 || testbits(m->flags, MF_NO_REWARD)
                 && mons_class_gives_xp(m->type, true)))
    {
        // This shows a note in the extended description that the monster is
        // worth no experience.
        mb.set(MB_NO_REWARD);

        // This displays an icon over the monster, and a status line when
        // examining them, which looks a little weird and unnecessary for
        // friendly monsters, as it's *always* the case with them.
        if (m->base_attitude != ATT_FRIENDLY)
            mb.set(MB_UNREWARDING);
    }

    // Ghostliness needed for name
    if (testbits(m->flags, MF_SPECTRALISED))
        mb.set(MB_SPECTRALISED);
    if (m->has_ench(ENCH_VAMPIRE_THRALL))
        mb.set(MB_VAMPIRE_THRALL);
    if (testbits(m->flags, MF_GUARDIAN))
        mb.set(MB_GUARDIAN);

    _add_name_info(m, milev);
    if (milev <= MILEV_NAME)
        return;

    holi = m->holiness();

    mintel = mons_intel(*m);
    hd = m->get_hit_dice();
    ac = m->armour_class();
    ev = m->evasion();
    base_ev = m->base_evasion();
    sh = m->shield_class();
    wl = m->willpower();
    slay = m->slaying(false, false);
    if (m->can_see_invisible())
        mb.set(MB_SEE_INVIS);
    if (m->nightvision())
        props[NIGHTVISION_KEY] = true;
    mresists = m->all_resists();
    mitemuse = mons_itemuse(*m);
    mbase_speed = mons_base_speed(*m);
    menergy = mons_energy(*m);
    can_go_frenzy = m->can_go_frenzy();
    can_feel_fear = m->can_feel_fear(false);
    can_shoot_through_monster = shoot_through_actor(&you, m);
    sleepwalking = m->sleepwalking();
    backlit = m->backlit(false);
    umbraed = m->umbra();

    // Not an MB_ because it's rare.
    if (m->cloud_immune())
        props[CLOUD_IMMUNE_MB_KEY] = true;

    if (m->airborne())
        mb.set(MB_AIRBORNE);
    if (mons_wields_two_weapons(*m))
        mb.set(MB_TWO_WEAPONS);
    if (!mons_can_regenerate(*m))
        mb.set(MB_NO_REGEN);
    if (m->haloed() && !m->umbraed())
        mb.set(MB_HALOED);
    if (!m->haloed() && m->umbraed())
        mb.set(MB_UMBRAED);
    if (m->liquefied_ground())
        mb.set(MB_SLOW_MOVEMENT);
    if (m->res_water_drowning())
        mb.set(MB_RES_DROWN);
    if (m->clarity())
        mb.set(MB_CLARITY);
    if (mons_res_blind(m->type) > 1)
        mb.set(MB_UNBLINDABLE);

    const int stab_bonus = stab_bonus_denom(find_player_stab_type(*m));
    if (stab_bonus == 1)
        mb.set(MB_STABBABLE);
    else if (stab_bonus == 4)
        mb.set(MB_MAYBE_STABBABLE);

    // BEH_SLEEP is meaningless on firewood, don't show it. But it *is*
    // meaningful on non-firewood non-threatening monsters (i.e. butterflies).
    if (!m->is_firewood() && m->asleep())
    {
        if (!m->can_hibernate(true))
            mb.set(MB_DORMANT);
        else
            mb.set(MB_SLEEPING);
    }
    else if (mons_is_threatening(*m))
    {
        // Applies to both friendlies and hostiles
        if (mons_is_fleeing(*m))
            mb.set(MB_FLEEING);
        else if (m->behaviour == BEH_WANDER)
        {
            if (m->is_stationary())
                mb.set(MB_UNAWARE);
            else
                mb.set(MB_WANDERING);
        }
        else if (m->foe == MHITNOT
                 && m->behaviour != BEH_BATTY
                 && m->hostile())
        {
            mb.set(MB_UNAWARE);
        }
        else if (mons_looks_distracted(*m))
            mb.set(MB_DISTRACTED);
    }

    for (auto &entry : m->enchantments)
    {
        monster_info_flags flag = ench_to_mb(*m, entry.first);
        if (flag != NUM_MB_FLAGS)
            mb.set(flag);
    }

    if (!is(MB_PHASE_SHIFT) || you.can_see_invisible())
        dam = mons_get_damage_level(*m);
    else
        dam = MDAM_OKAY;

    // Similarly, don't set invisibility stab UI for firewood.
    if (!you.visible_to(m) && !m->is_firewood() && !m->has_ench(ENCH_BLIND))
        mb.set(MB_CANT_SEE_YOU);

    if (type == MONS_SILENT_SPECTRE)
        mb.set(MB_SILENCING);

    if (you.beheld_by(*m))
        mb.set(MB_MESMERIZING);

    if (you.afraid_of(m))
        mb.set(MB_FEAR_INSPIRING);

    if (m->is_shapeshifter() && (m->flags & MF_KNOWN_SHIFTER))
        mb.set(MB_SHAPESHIFTER);

    if (m->known_chaos())
        mb.set(MB_CHAOTIC);

    if (m->type == MONS_OBLIVION_HOUND
        && (!m->props.exists(OBLIVION_HOUND_HOWLED_KEY) || !m->props[OBLIVION_HOUND_HOWLED_KEY])
        && !m->is_summoned())
    {
        mb.set(MB_READY_TO_HOWL);
    }

    if (m->is_silenced() && m->has_spells() && m->immune_to_silence())
        mb.set(MB_SILENCE_IMMUNE);

    if (m->reflection()) // technically might leak info, but probably fine
        mb.set(MB_REFLECTING);

    if (mons_is_pghost(type))
    {
        ASSERT(m->ghost);
        ghost_demon& ghost = *m->ghost;
        i_ghost.species = ghost.species;
        if (species::is_draconian(i_ghost.species) && ghost.xl < 7)
            i_ghost.species = SP_BASE_DRACONIAN;
        i_ghost.job = ghost.job;
        i_ghost.religion = ghost.religion;
        i_ghost.best_skill = ghost.best_skill;
        i_ghost.best_skill_rank = get_skill_rank(ghost.best_skill_level);
        i_ghost.xl_rank = ghost_level_to_rank(ghost.xl);
        i_ghost.ac = quantise(ghost.ac, 5);
        i_ghost.damage = ghost.damage;
        i_ghost.title = ghost.title;
        props[KNOWN_MAX_HP_KEY] = (int)ghost.max_hp;
        if (m->props.exists(MIRRORED_GHOST_KEY))
            props[MIRRORED_GHOST_KEY] = m->props[MIRRORED_GHOST_KEY];
    }
    // Otherwise the description lies wildly about the average hp of melee pan
    // lords, and an average player will have no idea how durable their canine
    // familiar really is - which matters when you want to keep it alive.
    else if (m->type == MONS_PANDEMONIUM_LORD
             || m->type == MONS_INUGAMI
             || m->type == MONS_ORC_APOSTLE
             || m->type == MONS_PLATINUM_PARAGON)
    {
        props[KNOWN_MAX_HP_KEY] = (int)(m->max_hit_points);
    }

    if (m->has_ghost_brand())
        props[SPECIAL_WEAPON_KEY] = m->ghost_brand();

    // m->ghost->colour is unsigned (8 bit), but COLOUR_INHERIT is -1 and
    // ghost_colour is an int. (...why)
    ghost_colour = m->ghost ? static_cast<int>(m->ghost->colour)
                            : static_cast<int>(COLOUR_INHERIT);

    // book loading for player ghost and vault monsters
    spells.clear();
    if (m->props.exists(CUSTOM_SPELLS_KEY) || mons_is_pghost(type)
        || type == MONS_PANDEMONIUM_LORD || type == MONS_ORC_APOSTLE)
    {
        spells = m->spells;
    }

    if (m->is_priest())
        props[PRIEST_KEY] = true;
    else if (m->is_actual_spellcaster())
        props[ACTUAL_SPELLCASTER_KEY] = true;

    if (m->has_spell_of_type(spschool::necromancy))
        props[NECROMANCER_KEY] = true;

    if (m->no_tele())
        mb.set(MB_NO_TELE);

    // assumes spell hd modifying effects are always public
    const int spellhd = m->spell_hd();
    if (spellhd != hd)
        props[SPELL_HD_KEY] = spellhd;

    for (int i = 0; i < MAX_NUM_ATTACKS; ++i)
    {
        // hydras are a mess!
        const int atk_index = m->has_hydra_multi_attack()
                                    ? m->type == MONS_DRAUGR && i > 0 ? 1 : 0
                                    : i;
        attack[i] = mons_attack_spec(*m, atk_index, true);
    }

    for (unsigned i = 0; i <= MSLOT_LAST_VISIBLE_SLOT; ++i)
    {
        bool ok;
        if (m->inv[i] == NON_ITEM)
            ok = false;
        else if (i == MSLOT_MISCELLANY)
            ok = false;
        else if (i == MSLOT_WAND && !m->likes_wand(env.item[m->inv[i]]))
            ok = false;
        else if (attitude == ATT_FRIENDLY)
            ok = true;
        else
            ok = true;
        if (ok)
        {
            inv[i].reset(new item_def(env.item[m->inv[i]]));
            // Monsters have unlimited ammo for wands and for non-net throwing.
            if (i == MSLOT_WAND)
                inv[i]->charges = 0;
            if (i == MSLOT_MISSILE && inv[i]->sub_type != MI_THROWING_NET)
                inv[i]->quantity = 1;
        }
    }

    fire_blocker = DNGN_UNSEEN;
    if (!crawl_state.arena_suspended
        && m->pos() != you.pos())
    {
        _blocked_ray(m->pos(), &fire_blocker);
    }

    // init names of constrictor and constrictees
    _add_constriction_info(m);
    constricting_name.clear();

    // Names of what this monster is directly constricting, if any
    if (m->constricting)
    {
        for (const auto &entry : *m->constricting)
        {
            const actor* const constrictee = actor_by_mid(entry);

            if (constrictee && constrictee->constricted_type == CONSTRICT_MELEE)
            {
                constricting_name.push_back("constricting "
                                            + constrictee->name(
                                                  _article_for(constrictee),
                                                  true));
            }
        }
    }

    if (!mons_has_attacks(*m))
        mb.set(MB_NO_ATTACKS);

    if (is_ally_target(*m))
        mb.set(MB_ALLY_TARGET);

    if (m->behaviour == BEH_WITHDRAW)
        mb.set(MB_RETREATING);

    if (m->props.exists(MAKHLEB_CRUCIBLE_VICTIM_KEY))
        mb.set(MB_FROZEN_IN_TERROR);

    if (m->props.exists(SOUL_SPLINTERED_KEY))
        mb.set(MB_SOUL_SPLINTERED);

    if (m->type == MONS_ASPIRING_FLESH && m->props.exists(PROTEAN_TARGET_KEY))
        props[PROTEAN_TARGET_KEY] = m->props[PROTEAN_TARGET_KEY];

    if (m->type == MONS_PLATINUM_PARAGON)
    {
        const int level = paragon_charge_level(*m);
        if (level == 2)
            mb.set(MB_FULLY_CHARGED);
        else if (level == 1)
            mb.set(MB_PARTIALLY_CHARGED);
    }

    if (m->type == MONS_SEISMOSAURUS_EGG && egg_is_incubating(*m))
        mb.set(MB_HATCHING);

    if (m->type == MONS_TREASURE_GOBLIN && treasure_goblin_wants_out(*m))
    {
        mb.set(treasure_goblin_about_to_leave(*m) ? MB_ABOUT_TO_ESCAPE
                                                  : MB_WANTS_OUT);
    }

    if (m->damage_immune(&you))
        mb.set(MB_PLAYER_DAMAGE_IMMUNE);

    if (m->flags & MF_TESSERACT_SPAWN)
        mb.set(MB_TESSERACT_SPAWN);

    if (m->sunder_is_ready())
        mb.set(MB_SUNDERING_READY);

    // this must be last because it provides this structure to Lua code
    if (milev > MILEV_SKIP_SAFE)
    {
        if (mons_is_safe(m))
            mb.set(MB_SAFE);
        else
            mb.set(MB_UNSAFE);
        if (m->is_firewood())
            mb.set(MB_FIREWOOD);
    }

    threat_range = m->threat_range();

    client_id = m->get_client_id();
    last_seen_at_turn = you.num_turns;
}

/// Player-known max HP information for a monster: "about 55", "243".
int monster_info::get_known_max_hp() const
{
    if (props.exists(KNOWN_MAX_HP_KEY))
        return props[KNOWN_MAX_HP_KEY].get_int();

    const int scale = 100;
    const int base_avg_hp = mons_class_is_derived(type) ?
                            derived_mon_avg_hp(type, hd, scale) :
                            mons_avg_hp(type, scale);
    int mhp = base_avg_hp;
    if (props.exists(VAULT_HD_KEY))
    {
        const int xl = props[VAULT_HD_KEY].get_int();
        const int base_xl = mons_class_hit_dice(type);
        mhp = base_avg_hp * xl / base_xl; // rounds down - close enough
    }

    if (type == MONS_SLIME_CREATURE)
        mhp *= slime_size;
    else if (type == MONS_SLYMDRA)
        mhp += num_heads * SLYMDRA_HP_PER_HEAD * scale;

    mhp /= scale;

    return mhp;
}

/// Player-known max HP information for a monster: "about 55", "243".
string monster_info::get_max_hp_desc() const
{
    int hp = get_known_max_hp();
    if (props.exists(KNOWN_MAX_HP_KEY))
    {
        // Indicate that this apostle's HP has been increased by Beogh
        if (type == MONS_ORC_APOSTLE && is(MB_TOUCH_OF_BEOGH))
            return make_stringf("*%d*", hp);

        return std::to_string(hp);
    }

    return make_stringf("~%d", hp);
}

/// HP regenerated every (scale) turns.
int monster_info::regen_rate(int scale) const
{
    int rate = 0;
    if (!can_regenerate() || is(MB_SICK) /* ? */)
        return 0;

    if (mons_class_fast_regen(type) || is(MB_GUARDIAN))
        rate = mons_class_regen_amount(type) * scale;
    else
    {
        // Duplicates monster::natural_regen_rate.
        const int divider = max(((15 - hd) + 2 /*round up*/) / 4, 1);
        rate = min(scale, max(1, hd * scale / (divider * 25)));
    }

    // XXX: This rounds slightly inaccurately, and also doesn't say that it's
    //      an approximation when monster hp isn't known for sure. Still, it's
    //      probably close enough?
    if (is(MB_REGENERATION))
        rate += 3 + get_known_max_hp() / 20;

    return rate;
}

/**
 * Calculate some defender-specific effects on an attacker's to-hit.
 */
int monster_info::lighting_modifiers() const
{
    int mod = 0;
    if (backlit)
        mod += BACKLIGHT_TO_HIT_BONUS;
    if (umbraed && !you.nightvision())
        mod += UMBRA_TO_HIT_MALUS;
    return mod;
}

/**
 * Name the given mutant beast tier.
 *
 * @param xl_tier   The beast_tier in question.
 * @return          The name of the tier; e.g. "juvenile".
 */
static string _mutant_beast_tier_name(short xl_tier)
{
    if (xl_tier < 0 || xl_tier >= NUM_BEAST_TIERS)
        return "buggy";
    return mutant_beast_tier_names[xl_tier];
}

/**
 * Name the given mutant beast facet.
 *
 * @param xl_tier   The beast_facet in question.
 * @return          The name of the facet; e.g. "bat".
 */
static string _mutant_beast_facet(int facet)
{
    if (facet < 0 || facet >= NUM_BEAST_FACETS)
        return "buggy";
    return mutant_beast_facet_names[facet];
}


string monster_info::db_name() const
{
    if (type == MONS_DANCING_WEAPON && inv[MSLOT_WEAPON])
        return inv[MSLOT_WEAPON]->name(DESC_DBNAME, false, false, false, false);

    if (type == MONS_SENSED)
        return get_monster_data(base_type)->name;

    // Otherwise the game gets confused over the weapon and monster having the same name.
    if (type == MONS_ASSASSIN_CENTIPEDE)
        return "assassin centipede monster";

    return get_monster_data(type)->name;
}

string monster_info::_core_name() const
{
    monster_type nametype = type;

    if (mons_class_is_derived(type))
    {
        if (mons_is_unique(base_type))
            nametype = mons_species(base_type);
        else
            nametype = base_type;
    }
    else if (mons_class_is_remnant(type) || type == MONS_SENSED)
        nametype = base_type;

    string s;

    if (is(MB_NAME_REPLACE))
        s = mname;
    else if (invalid_monster_type(nametype) && nametype != MONS_PROGRAM_BUG)
        s = "INVALID MONSTER";
    else
    {
        const char* slime_sizes[] = {"buggy ", "", "large ", "very large ",
                                               "enormous ", "titanic "};
        s = get_monster_data(nametype)->name;

        if (mons_is_draconian_job(type) && base_type != MONS_NO_MONSTER)
            s = draconian_colour_name(base_type) + " " + s;

        switch (type)
        {
        case MONS_SLIME_CREATURE:
            ASSERT((size_t) slime_size < ARRAYSZ(slime_sizes));
            s = slime_sizes[slime_size] + s;
            break;
        case MONS_UGLY_THING:
        case MONS_VERY_UGLY_THING:
            s = ugly_thing_colour_name(_colour) + " " + s;
            break;

        case MONS_DANCING_WEAPON:
        case MONS_SPECTRAL_WEAPON:
            if (inv[MSLOT_WEAPON])
            {
                const item_def& item = *inv[MSLOT_WEAPON];
                s = "dancing " + item.name(DESC_PLAIN);
            }
            break;

        case MONS_ARMOUR_ECHO:
            if (inv[MSLOT_ARMOUR])
            {
                const item_def& item = *inv[MSLOT_ARMOUR];
                s = "echoed " + item.name(DESC_PLAIN);
            }
            break;

        case MONS_HAUNTED_ARMOUR:
            if (inv[MSLOT_ARMOUR])
            {
                const item_def& item = *inv[MSLOT_ARMOUR];
                s = "haunted " + item.name(DESC_QUALNAME);
            }
            break;

        case MONS_PLAYER_GHOST:
            s = apostrophise(mname) + " ghost";
            break;
        case MONS_PLAYER_ILLUSION:
            s = apostrophise(mname) + " illusion";
            break;
        case MONS_PANDEMONIUM_LORD:
            s = mname;
            break;
        case MONS_LIVING_SPELL:
            if (has_spells())
            {
                switch (spells[0].spell)
                {
                case SPELL_PETRIFY:
                    s = "living petrification spell";
                    break;
                case SPELL_LEHUDIBS_CRYSTAL_SPEAR:
                    s = "living crystal spell";
                    break;
                case SPELL_SMITING:
                    s = "living smiting commandment";
                    break;
                case SPELL_ICEBLAST:
                    s = "living iceblast spell";
                    break;
                default:
                    s = make_stringf("living %s spell", lowercase_string(spell_title(spells[0].spell)).c_str());
                    break;
                }
            }
            break;
        case MONS_CHAOS_BATTLESHAPE:
            switch (number)
            {
                case 0:
                case 1:     s = "battlepyramid";        break;
                case 2:
                case 3:     s = "battlecube";           break;
                case 4:
                case 5:     s = "battleoctahedron";     break;
                case 6:     s = "battledodecahedron";   break;
                case 7:     s = "battlebifrustum";      break;
            }
        default:
            break;
        }
    }

    //XXX: Hack to get poly'd uniques with MB_NAME_THE who leave corpses to look right.
    if (is(MB_NAME_SUFFIX)
        && type != MONS_LERNAEAN_HYDRA
        && type != MONS_ENCHANTRESS)
    {
        s += " " + mname;
    }
    else if (is(MB_NAME_ADJECTIVE))
        s = mname + " " + s;

    return s;
}

string monster_info::_apply_adjusted_description(description_level_type desc,
                                                 const string& s) const
{
    if (desc == DESC_ITS)
        desc = DESC_THE;

    if (is(MB_NAME_THE) && desc == DESC_A)
        desc = DESC_THE;

    if (attitude == ATT_FRIENDLY && desc == DESC_THE)
        desc = DESC_YOUR;

    return apply_description(desc, s);
}

string monster_info::common_name(description_level_type desc) const
{
    const string core = _core_name();
    const bool nocore = mons_class_is_derived(type)
                          && mons_is_unique(base_type)
                          // XXX: Hack to keep zombified Gehenna SoH's name.
                          && (base_type == mons_species(base_type)
                              && base_type != MONS_SERPENT_OF_HELL)
                        || type == MONS_MUTANT_BEAST && !is(MB_NAME_REPLACE);

    ostringstream ss;

    if (props.exists(HELPLESS_KEY))
        ss << "helpless ";

    if (is(MB_KNOWN_INVIS) || is(MB_REMEMBERED_INVIS))
        ss << "invisible ";

    if (type == MONS_SPECTRAL_THING && !is(MB_NAME_ZOMBIE) && !nocore)
        ss << "spectral ";

    if (type == MONS_BOUND_SOUL && !is(MB_NAME_ZOMBIE) && !nocore)
        ss << "bound ";

    if (is(MB_SPECTRALISED))
        ss << "ghostly ";

    if (is(MB_VAMPIRE_THRALL))
        ss << "vampire ";

    if (type == MONS_SENSED && !mons_is_sensed(base_type))
        ss << "sensed ";

    if (type == MONS_BALLISTOMYCETE)
        ss << (is_active ? "active " : "");

    if (has_hydra_multi_attack()
        && type != MONS_SENSED
        && !mons_class_is_remnant(type))
    {
        // Invisible hydra have an unknown number of heads.
        if (num_heads > 0 && !is(MB_KNOWN_INVIS))
        {
            if (num_heads < 11)
                ss << number_in_words(num_heads);
            else
                ss << std::to_string(num_heads);

            ss << "-headed ";
        }
    }

    if (type == MONS_MUTANT_BEAST && !is(MB_NAME_REPLACE))
    {
        const int xl = props[MUTANT_BEAST_TIER].get_short();
        const int tier = mutant_beast_tier(xl);
        ss << _mutant_beast_tier_name(tier) << " ";
        for (auto facet : props[MUTANT_BEAST_FACETS].get_vector())
            ss << _mutant_beast_facet(facet.get_int()); // no space between
        ss << " beast";
    }

    if (!nocore)
        ss << core;

    // Add suffixes.
    switch (type)
    {
    case MONS_ZOMBIE:
        if (!is(MB_NAME_ZOMBIE))
            ss << (nocore ? "" : " ") << "zombie";
        break;
    case MONS_DRAUGR:
        if (!is(MB_NAME_ZOMBIE))
            ss << (nocore ? "" : " ") << "draugr";
        break;
    case MONS_SIMULACRUM:
        if (!is(MB_NAME_ZOMBIE))
            ss << (nocore ? "" : " ") << "simulacrum";
        break;
    case MONS_SPECTRAL_THING:
        if (nocore)
            ss << "spectre";
        break;
    case MONS_BOUND_SOUL:
        if (nocore)
            ss << "bound soul";
        break;
    case MONS_PILLAR_OF_SALT:
        if (base_type != type)
            ss << (nocore ? "" : " ") << "shaped pillar of salt";
        break;
    case MONS_BLOCK_OF_ICE:
        if (base_type != type)
            ss << (nocore ? "" : " ") << "shaped block of ice";
        break;
    case MONS_MANNEQUIN:
        ss << " mannequin";
        break;
    default:
        break;
    }

    if (is(MB_SHAPESHIFTER))
    {
        // If momentarily in original form, don't display "shaped
        // shifter".
        if (mons_genus(type) != MONS_SHAPESHIFTER)
            ss << " shaped shifter";
    }

    string s;
    // only respect unqualified if nothing was added ("Sigmund" or "The spectral Sigmund")
    if (!is(MB_NAME_UNQUALIFIED) || has_proper_name() || ss.str() != core)
        s = _apply_adjusted_description(desc, ss.str());
    else
        s = ss.str();

    if (desc == DESC_ITS)
        s = apostrophise(s);

    return s;
}

bool monster_info::has_proper_name() const
{
    // Some ghost demon monsters (Pan lords, player ghosts, and player
    // illusions) have name overrides.
    return !mname.empty()
            && type != MONS_PANDEMONIUM_LORD
            && type != MONS_PLAYER_GHOST
            && type != MONS_PLAYER_ILLUSION
            && !is(MB_NAME_REPLACE) && !is(MB_NAME_ADJECTIVE) && !is(MB_NAME_SUFFIX);
}

string monster_info::proper_name(description_level_type desc) const
{
    if (has_proper_name())
    {
        if (desc == DESC_ITS)
            return apostrophise(mname);
        else
            return mname;
    }
    else
        return common_name(desc);
}

string monster_info::full_name(description_level_type desc) const
{
    if (desc == DESC_NONE)
        return "";

    if (has_proper_name())
    {
        string s = mname + " the " + common_name();
        if (desc == DESC_ITS)
            s = apostrophise(s);
        return s;
    }
    else
        return common_name(desc);
}

// Needed because gcc 4.3 sort does not like comparison functions that take
// more than 2 arguments.
bool monster_info::less_than_wrapper(const monster_info& m1,
                                     const monster_info& m2)
{
    return monster_info::less_than(m1, m2, false);
}

// Sort monsters by (in that order): attitude, difficulty, type, visibility status
bool monster_info::less_than(const monster_info& m1, const monster_info& m2,
                             bool consolidate)
{
    // This awkward ordering (checking m2 before m1) is required to satisfy
    // std::sort's contract. Specifically, if m1 and m2 are both ancestors
    // (e.g. through phantom mirror), we want them to compare equal. To signify
    // "equal", we must say that neither is less than the other, rather than
    // saying that both are less than each other.
    if (mons_is_hepliaklqana_ancestor(m2.type))
        return false;
    else if (mons_is_hepliaklqana_ancestor(m1.type))
        return true;

    if (m1.attitude < m2.attitude)
        return true;
    else if (m1.attitude > m2.attitude)
        return false;

    // Force plain but different coloured draconians to be treated like the
    // same sub-type.
    if (consolidate
        && mons_is_base_draconian(m1.type)
        && mons_is_base_draconian(m2.type))
    {
        return false;
    }

    int diff_delta = mons_avg_hp(m1.type) - mons_avg_hp(m2.type);

    // By descending difficulty
    if (diff_delta > 0)
        return true;
    else if (diff_delta < 0)
        return false;

    if (m1.type < m2.type)
        return true;
    else if (m1.type > m2.type)
        return false;

    // Never distinguish between dancing weapons.
    // The above checks guarantee that *both* monsters are of this type.
    if (m1.type == MONS_DANCING_WEAPON || m1.type == MONS_ARMOUR_ECHO)
        return false;

    if (m1.type == MONS_SLIME_CREATURE)
        return m1.slime_size > m2.slime_size;

    if (m1.type == MONS_BALLISTOMYCETE)
        return m1.is_active && !m2.is_active;

    // Shifters after real monsters of the same type.
    if (m1.is(MB_SHAPESHIFTER) != m2.is(MB_SHAPESHIFTER))
        return m2.is(MB_SHAPESHIFTER);

    // Spectralised after the still-living. There's not terribly much
    // difference, but this keeps us from combining them in the monster
    // list so they all appear to be spectralised.
    if (m1.is(MB_SPECTRALISED) != m2.is(MB_SPECTRALISED))
        return m2.is(MB_SPECTRALISED);

    if (!consolidate)
    {
        if (mons_class_is_derived(m1.type))
        {
            // Because of the type checks above, if one of the two is zombified, so
            // is the other, and of the same type.
            if (m1.base_type < m2.base_type)
                return true;
            else if (m1.base_type > m2.base_type)
                return false;
        }

        // Both monsters are hydras or hydra zombies, sort by number of heads.
        if (m1.has_hydra_multi_attack())
        {
            if (m1.num_heads > m2.num_heads)
                return true;
            else if (m1.num_heads < m2.num_heads)
                return false;
        }
    }

    if (m1.is(MB_KNOWN_INVIS) != m2.is(MB_KNOWN_INVIS))
        return m2.is(MB_KNOWN_INVIS);

    if (m1.is(MB_REMEMBERED_INVIS) != m2.is(MB_REMEMBERED_INVIS))
        return m2.is(MB_REMEMBERED_INVIS);

    if (!consolidate || mons_is_pghost(m1.type))
        return m1.mname < m2.mname;

    return false;
}

static string _verbose_info(const monster_info& mi)
{
    string desc= "";
    vector<monster_info> miv;
    miv.push_back(mi);
    mons_conditions_string(desc, miv, 0, 1, false);
    return desc;
}

string monster_info::pluralised_name(bool fullname) const
{
    // Don't pluralise uniques, ever. Multiple copies of the same unique
    // are unlikely in the dungeon currently, but quite common in the
    // arena. This prevents "4 Gra", etc. {due}
    // Unless it's Mara, who summons illusions of himself.
    if (mons_is_unique(type) && type != MONS_MARA)
        return common_name();
    else if (mons_genus(type) == MONS_DRACONIAN && !is(MB_NAME_REPLACE))
        return pluralise_monster(mons_type_name(MONS_DRACONIAN, DESC_PLAIN));
    else if ((type == MONS_UGLY_THING || type == MONS_VERY_UGLY_THING
                || type == MONS_DANCING_WEAPON || type == MONS_SPECTRAL_WEAPON
                || type == MONS_ARMOUR_ECHO || type == MONS_MUTANT_BEAST
                || type == MONS_HAUNTED_ARMOUR || type == MONS_LIVING_SPELL
                || !fullname)
            && !is(MB_NAME_REPLACE))

    {
        return pluralise_monster(mons_type_name(type, DESC_PLAIN));
    }
    else
        return pluralise_monster(common_name());
}

void monster_info::to_string(int count, string& desc, int& desc_colour,
                             bool fullname, const char *adj,
                             bool verbose) const
{
    ostringstream out;
    monster_list_colour_type colour_type = NUM_MLC;

    string full = count == 1 ? full_name() : pluralised_name(fullname);

    if (adj && starts_with(full, "the "))
        full.erase(0, 4);

    // TODO: this should be done in a much cleaner way, with code to
    // merge multiple monster_infos into a single common structure
    if (count != 1)
        out << count << " ";
    if (adj)
        out << adj << " ";
    out << full;

#ifdef DEBUG_DIAGNOSTICS
    out << " av" << mons_avg_hp(type);
#endif

    if (count == 1 && verbose)
       out << _verbose_info(*this);

    // Friendliness
    switch (attitude)
    {
    case ATT_FRIENDLY:
        colour_type = MLC_FRIENDLY;
        break;
    case ATT_GOOD_NEUTRAL:
    case ATT_MARIONETTE:
#if TAG_MAJOR_VERSION == 34
    case ATT_OLD_STRICT_NEUTRAL:
#endif
        if (fellow_slime())
            out << " (fellow slime)";
        colour_type = MLC_GOOD_NEUTRAL;
        break;
    case ATT_NEUTRAL:
        colour_type = MLC_NEUTRAL;
        break;
    case ATT_HOSTILE:
        if (has_unusual_items())
        {
            colour_type = MLC_UNUSUAL;
            break;
        }
        if (is(MB_KNOWN_INVIS) || is(MB_REMEMBERED_INVIS))
        {
            colour_type = MLC_UNUSUAL;
            break;
        }
        switch (threat)
        {
        case MTHRT_TRIVIAL: colour_type = MLC_TRIVIAL; break;
        case MTHRT_EASY:    colour_type = MLC_EASY;    break;
        case MTHRT_TOUGH:   colour_type = MLC_TOUGH;   break;
        case MTHRT_NASTY:   colour_type = MLC_NASTY;   break;
        default:;
        }
        break;
    }

    if (colour_type < NUM_MLC)
        desc_colour = Options.monster_list_colours[colour_type];

    // We still need something, or we'd get the last entry's colour.
    if (desc_colour < 0)
        desc_colour = LIGHTGREY;

    desc = out.str();
}

static bool _hide_moninfo_flag(monster_info_flags f)
{
    if (crawl_state.game_is_arena() &&
        (f == MB_DISTRACTED || f == MB_CANT_SEE_YOU))
    {
        // the wording on these doesn't make sense in the arena, so hide.
        return true;
    }
    return false;
}

vector<string> monster_info::attributes() const
{
    vector<string> v;
    for (auto& name : monster_info_flag_names)
    {
        if (is(name.flag) && !_hide_moninfo_flag(name.flag))
        {
            // Hide this for better flavour messaging
            if (name.flag == MB_PARALYSED && is(MB_FROZEN_IN_TERROR))
                continue;

            // TODO: just use `do_mon_str_replacements`?
            v.push_back(replace_all(name.long_singular,
                                    "@possessive@",
                                    pronoun(PRONOUN_POSSESSIVE)));
        }
    }

    if (type == MONS_NAMELESS_REVENANT)
    {
        const int num_memories = props.exists(NOBODY_MEMORIES_KEY)
                                    ? props[NOBODY_MEMORIES_KEY].get_vector().size()
                                    : NOBODY_MAX_MEMORIES;
        v.push_back(make_stringf("%d %s left", num_memories,
                                               num_memories == 1 ? "memory" : "memories"));
    }

    return v;
}

string monster_info::wounds_description_sentence() const
{
    const string wounds = wounds_description();
    if (wounds.empty())
        return "";
    else
    {
        return string(pronoun(PRONOUN_SUBJECTIVE)) + " "
               + conjugate_verb("are", pronoun_plurality())
               + " " + wounds + ".";
    }
}

string monster_info::wounds_description(bool use_colour) const
{
    if (dam == MDAM_OKAY)
        return "";

    string desc = get_damage_level_string(holi, dam);
    if (use_colour)
    {
        const int col = channel_to_colour(MSGCH_MONSTER_DAMAGE, dam);
        desc = colour_string(desc, col);
    }
    return desc;
}

string monster_info::constriction_description() const
{
    string cinfo = "";
    bool bymsg = false;

    if (!constrictor_name.empty())
    {
        cinfo += constrictor_name;
        bymsg = true;
    }

    string constricting = comma_separated_line(constricting_name.begin(),
                                               constricting_name.end());

    if (!constricting.empty())
    {
        if (bymsg)
            cinfo += ", ";
        cinfo += constricting;
    }
    return cinfo;
}

int monster_info::randarts(artefact_prop_type ra_prop) const
{
    int ret = 0;

    if (itemuse() >= MONUSE_STARTING_EQUIPMENT)
    {
        item_def* weapon = inv[MSLOT_WEAPON].get();
        item_def* second = inv[MSLOT_ALT_WEAPON].get(); // Two-headed ogres, etc.
        item_def* armour = inv[MSLOT_ARMOUR].get();
        item_def* shield = inv[MSLOT_SHIELD].get();
        item_def* ring   = inv[MSLOT_JEWELLERY].get();

        if (weapon && weapon->base_type == OBJ_WEAPONS && is_artefact(*weapon))
            ret += artefact_property(*weapon, ra_prop);

        if (second && second->base_type == OBJ_WEAPONS && is_artefact(*second))
            ret += artefact_property(*second, ra_prop);

        if (armour && armour->base_type == OBJ_ARMOUR && is_artefact(*armour))
            ret += artefact_property(*armour, ra_prop);

        if (shield && shield->base_type == OBJ_ARMOUR && is_artefact(*shield))
            ret += artefact_property(*shield, ra_prop);

        if (ring && ring->base_type == OBJ_JEWELLERY && is_artefact(*ring))
            ret += artefact_property(*ring, ra_prop);
    }

    return ret;
}

/**
 * Can the monster described by this monster_info see invisible creatures?
 */
bool monster_info::can_see_invisible() const
{
    return is(MB_SEE_INVIS);
}

/**
 * Does the monster described by this monster_info ignore umbra acc penalties?
 */
bool monster_info::nightvision() const
{
    return props.exists(NIGHTVISION_KEY);
}

int monster_info::willpower() const
{
    return wl;
}

int monster_info::slaying() const
{
    return slay;
}

static bool _add_energy_desc(int energy, string name, int speed, vector<string> &out)
{
    if (energy == 10)
        return false;

    ASSERT(energy);
    const int perc = speed * 100 / energy;
    out.push_back(make_stringf("%s: %d%%", name.c_str(), perc));
    return true;
}

string monster_info::speed_description() const
{
    const int speed = base_speed();
    if (!speed) // something weird - let's not touch it
        return "";

    const bool unusual_speed = speed != 10;
    const mon_energy_usage default_energy = DEFAULT_ENERGY;
    const bool unusual_energy = !(menergy == default_energy);
    const int travel_delay = menergy.move * 10 / speed;
    const int player_travel_delay = player_movement_speed(false, false);
    // Don't show a difference in travel speed between players and statues,
    // tentacle segments, etc.
    const int travel_delay_diff = mons_class_flag(type, M_STATIONARY) ? 0
        : travel_delay - player_travel_delay;
    if (!unusual_speed && !unusual_energy && !travel_delay_diff)
        return "";

    ostringstream result;
    result << "Speed: " << speed * 10 << "%";

    vector<string> unusuals;

    _add_energy_desc(menergy.attack, "attack", speed, unusuals);
    _add_energy_desc(menergy.missile, "shoot", speed, unusuals);
    _add_energy_desc(menergy.move, "travel", speed, unusuals);
    if (menergy.swim != menergy.move)
        _add_energy_desc(menergy.swim, "swim", speed, unusuals);
    // If we ever add a non-magical monster with fast/slow abilities,
    // we'll need to update this.
    _add_energy_desc(menergy.spell, is_priest() ? "pray" : "magic",
                     speed, unusuals);

    if (!unusuals.empty())
        result << " (" << join_strings(unusuals.begin(), unusuals.end(), ", ") << ")";

    if (type == MONS_SIXFIRHY || type == MONS_JIANGSHI)
        result << " (but often pauses)";
    else if (travel_delay_diff)
    {
        const bool slow = travel_delay_diff > 0;
        const string diff_desc = slow ? "slower" : "faster";
        result << " (normally travels " << diff_desc << " than you)";
        // It would be interesting to qualify this with 'on land',
        // if appropriate, but sort of annoying to get player swim speed.
    }

    return result.str();
}

bool monster_info::wields_two_weapons() const
{
    return is(MB_TWO_WEAPONS);
}

bool monster_info::can_regenerate() const
{
    return !is(MB_NO_REGEN);
}

int monster_info::reach_range(bool items) const
{
    const monsterentry *e = get_monster_data(mons_class_is_derived(type)
                                             ? base_type : type);
    ASSERT(e);
    int range = 1;

    for (int i = 0; i < MAX_NUM_ATTACKS; ++i)
        range = max(range, attack[i].reach);

    if (items)
    {
        const item_def *weapon = inv[MSLOT_WEAPON].get();
        if (weapon)
        {
            const int wpn_reach = weapon_reach(*weapon);
            for (int i = 0; i < MAX_NUM_ATTACKS; ++i)
                if (attack[i].type == AT_HIT || attack[i].type == AT_WEAP_ONLY)
                    range = max(range, attack[i].reach + wpn_reach - 1);
        }
    }

    return range;
}

size_type monster_info::body_size() const
{
    return mons_class_body_size(base_type, PSIZE_BODY, slime_size);
}

bool monster_info::net_immune() const
{
    // nets go right through (but weapons don't..?)
    return mons_class_flag(type, M_INSUBSTANTIAL)
        || mons_class_flag(type, M_AMORPHOUS)
    // tentacles are too weird. don't mess with em
        || mons_is_tentacle_or_tentacle_segment(type)
    // if you net something that doesn't move (positionally or attacking),
    // it seems like that does nothing, right? the net just hangs there
        || attack[0].type == AT_NONE
           && mons_class_is_stationary(base_type);
}

bool monster_info::net_escape_capable() const
{
    for (const auto& spell : get_unique_spells(*this))
        if (is_monster_net_escape_spell(spell.spell))
            return true;

    return false;
}

bool monster_info::helpless() const
{
    return is(MB_PARALYSED) || is(MB_PETRIFIED);
}

bool monster_info::asleep() const
{
    // BEH_SLEEP becomes either of these flags
    return is(MB_DORMANT) || is(MB_SLEEPING);
}

bool monster_info::incapacitated() const
{
    // Duplicates actor::incapacitated
    return helpless()
            || asleep()
            || is(MB_CONFUSED)
            || is(MB_CAUGHT);
}

bool monster_info::airborne() const
{
    return is(MB_AIRBORNE);
}

bool monster_info::fellow_slime() const {
    return attitude == ATT_GOOD_NEUTRAL
        && have_passive(passive_t::neutral_slimes)
        && mons_class_is_slime(type);
}

vector<string> monster_info::get_unusual_items() const
{
    vector<string> names;
    for (unsigned int i = 0; i <= MSLOT_LAST_VISIBLE_SLOT; ++i)
    {
        if (!inv[i])
            continue;

        const item_def* item = inv[i].get();
        if (item_is_unusual(*item))
            names.push_back(item->name(DESC_A, false, false, true, false));
    }
    return names;
}

bool monster_info::has_unusual_items() const
{
    return attitude == ATT_HOSTILE && !get_unusual_items().empty();
}

// Only checks for spells from preset monster spellbooks.
// Use monster.h's has_spells for knowing a monster has spells
bool monster_info::has_spells() const
{
    // Some monsters have a special book but may not have any spells anyways.
    if (props.exists(CUSTOM_SPELLS_KEY))
        return spells.size() > 0 && spells[0].spell != SPELL_NO_SPELL;

    // Almost all draconians have breath spells.
    if (mons_genus(draconian_subspecies()) == MONS_DRACONIAN
        && draconian_subspecies() != MONS_GREY_DRACONIAN
        && draconian_subspecies() != MONS_DRACONIAN)
    {
        return true;
    }

    // Wand spells
    if (get_wand_spell() != SPELL_NO_SPELL)
        return true;

    const mon_spellbook_type book = get_spellbook(*this);

    if (book == MST_NO_SPELLS)
        return false;

    // Ghosts / pan lords may have custom spell lists, so check spells directly
    if (book == MST_GHOST || type == MONS_PANDEMONIUM_LORD || type == MONS_ORC_APOSTLE)
        return spells.size() > 0;

    return true;
}

bool monster_info::antimagic_susceptible() const
{
    return has_spells()
       && !get_unique_spells(*this, MON_SPELL_ANTIMAGIC_MASK).empty();
}

/// What hd does this monster cast spells with? May vary from actual HD.
int monster_info::spell_hd(spell_type spell) const
{
    UNUSED(spell);
    if (!props.exists(SPELL_HD_KEY))
        return hd;
    return props[SPELL_HD_KEY].get_int();
}

/// What spell does this monster know because of the wand it's holding (if any)?
spell_type monster_info::get_wand_spell() const
{
    if (itemuse() < MONUSE_STARTING_EQUIPMENT)
        return SPELL_NO_SPELL;

    const item_def* wand = inv[MSLOT_WAND].get();
    if (!wand)
        return SPELL_NO_SPELL;

    const wand_type wandtyp = static_cast<wand_type>(wand->sub_type);
    // Don't count unidentified wands
    if (wandtyp >= NUM_WANDS)
        return SPELL_NO_SPELL;
    return spell_in_wand(wandtyp);
}

unsigned monster_info::colour(bool base_colour) const
{
    if (!base_colour && Options.mon_glyph_overrides.count(type)
        && Options.mon_glyph_overrides[type].col)
    {
        return Options.mon_glyph_overrides[type].col;
    }
    else if (_colour == COLOUR_INHERIT)
        return mons_class_colour(type);
    else
    {
        ASSERT_RANGE(_colour, 0, NUM_COLOURS);
        return _colour;
    }
}

void monster_info::set_colour(int col)
{
    ASSERT_RANGE(col, -1, NUM_COLOURS);
    _colour = col;
}

/**
 * Does this monster have the given enchantment,
 * to the best of the player's knowledge?
 *
 * Only handles trivially mapped MBs.
 */
bool monster_info::has_trivial_ench(enchant_type ench) const
{
    monster_info_flags *flag = map_find(trivial_ench_mb_mappings, ench);
    return flag && is(*flag);
}

// Can this monster be affected by Yara's Violent Unravelling, to the best of
// the player's knowledge?
bool monster_info::unravellable() const
{
    if (is(MB_ABJURABLE))
        return true;

    // NOTE: assumes that all debuffable enchantments are trivially mapped
    // to MBs.

    // can't debuff innately invisible monsters
    if (is(MB_INVISIBLE) && !mons_class_flag(type, M_INVIS))
        return true;

    return any_of(begin(dispellable_enchantments),
                  end(dispellable_enchantments),
                  [this](enchant_type ench) -> bool
                  { return this->has_trivial_ench(ench); });
}

// Gets the monster_info of all monsters in LoS which the player can either see
// or is aware of while they're invisible.
//
// If invis_mons is non-null, puts all invisible monsters into invis_mons instead of mons.
void get_nearby_monster_info(vector<monster_info>& mons,
                             vector<monster_info>* invis_mons)
{
    vector<monster* > visible;
    if (crawl_state.game_is_arena())
    {
        for (monster_iterator mi; mi; ++mi)
            visible.push_back(*mi);
    }
    else
        visible = get_nearby_monsters();

    // Include invisible monsters the player knew *used* to be in LoS, even if
    // they aren't sure where they are right now.
    vector<monster_info> unknown = env.invis_knowledge.get_unknown_in_los();
    for (auto entry : unknown)
    {
        if (invis_mons)
            invis_mons->push_back(entry);
        else
            mons.push_back(entry);
    }

    for (monster *mon : visible)
    {
        if (mons_is_threatening(*mon)
            || mon->is_child_tentacle())
        {
            if (invis_mons && !mon->visible_to(&you))
                invis_mons->emplace_back(mon);
            else
                mons.emplace_back(mon);
        }
    }
    sort(mons.begin(), mons.end(), monster_info::less_than_wrapper);
    if (invis_mons)
        sort(invis_mons->begin(), invis_mons->end(), monster_info::less_than_wrapper);
}

void mons_to_string_pane(string& desc, int& desc_colour, bool fullname,
                         const vector<monster_info>& mi, int start,
                         int count)
{
    mi[start].to_string(count, desc, desc_colour, fullname, nullptr, false);
    mons_conditions_string(desc, mi, start, count, true);
}

static bool _has_polearm(const monster_info& mi)
{
    if (mi.itemuse() >= MONUSE_STARTING_EQUIPMENT)
    {
        const item_def* weapon = mi.inv[MSLOT_WEAPON].get();
        if (weapon && weapon_reach(*weapon) >= 2)
            return true;

        const item_def* alt_weapon = mi.inv[MSLOT_ALT_WEAPON].get();
        if (alt_weapon && weapon_reach(*alt_weapon) >= 2)
            return true;

        return false;
    }
    else
        return mi.type == MONS_DANCING_WEAPON && mi.reach_range() >= 2;
}

static bool _has_launcher(const monster_info& mi)
{
    if (mi.itemuse() < MONUSE_STARTING_EQUIPMENT)
        return false;

    const item_def* weapon = mi.inv[MSLOT_WEAPON].get();
    if (weapon && is_range_weapon(*weapon))
        return true;

    const item_def* alt_weapon = mi.inv[MSLOT_ALT_WEAPON].get();
    if (alt_weapon && is_range_weapon(*alt_weapon))
        return true;

    return false;
}

static bool _has_missile(const monster_info& mi)
{
    if (mi.itemuse() >= MONUSE_STARTING_EQUIPMENT)
    {
        const item_def* missile = mi.inv[MSLOT_MISSILE].get();
        // Assume that if the monster don't pick up items they can't use.
        return missile && is_throwable(nullptr, *missile);
    }
    else
        return false;
}
static bool _has_wand(const monster_info& mi)
{
     if (mi.itemuse() >= MONUSE_STARTING_EQUIPMENT)
         return mi.inv[MSLOT_WAND].get();
     return false;
}

static bool _has_attack_flavour(const monster_info& mi, attack_flavour af)
{
    for (int i = 0; i < MAX_NUM_ATTACKS; ++i)
    {
        const mon_attack_def &attack = mi.attack[i];
        if (attack.flavour == af)
            return true;
    }
    return false;
}

static string _condition_string(int num, int count,
                                const monster_info_flag_name& name)
{
    const string& word = (1 == num) ? name.short_singular : name.plural;

    if (count == num)
        return word;
    else
        return make_stringf("%d %s", num, word.c_str());
}

void mons_conditions_string(string& desc, const vector<monster_info>& mi,
                            int start, int count, bool equipment)
{
    vector<string> conditions;

    if (equipment)
    {
        int wand_count = 0;
        int polearm_count = 0;
        int launcher_count = 0;
        int missile_count = 0;
        int reach_count = 0;
        int constrict_count = 0;
        int trample_count = 0;
        int drag_count = 0;

        for (int j = start; j < start + count; ++j)
        {
            if (_has_wand(mi[j]))
                wand_count++;
            if (_has_polearm(mi[j]))
                polearm_count++;
            if (_has_launcher(mi[j]))
                launcher_count++;
            else if (_has_missile(mi[j]))
                missile_count++;
            if (mi[j].reach_range(false) > 1)
                reach_count++;
            if (_has_attack_flavour(mi[j], AF_CONSTRICT))
                constrict_count++;
            if (_has_attack_flavour(mi[j], AF_TRAMPLE))
                trample_count++;
            if (_has_attack_flavour(mi[j], AF_DRAG))
                drag_count++;
        }

        if (wand_count)
        {
            conditions.push_back(_condition_string(wand_count, count,
                                                   {MB_UNSAFE, "wand",
                                                    "wand", "wands"}));
        }

        if (polearm_count)
        {
            conditions.push_back(_condition_string(polearm_count, count,
                                                   {MB_UNSAFE, "polearm",
                                                    "polearm", "polearms"}));
        }

        if (launcher_count)
        {
            conditions.push_back(_condition_string(launcher_count, count,
                                                   {MB_UNSAFE, "launcher",
                                                    "launcher", "launchers"}));
        }

        if (missile_count)
        {
            conditions.push_back(_condition_string(missile_count, count,
                                                   {MB_UNSAFE, "missile",
                                                    "missile", "missiles"}));
        }

        if (reach_count)
        {
            conditions.push_back(_condition_string(reach_count, count,
                                                   {MB_UNSAFE, "reaching",
                                                    "reaching", "reaching"}));
        }

        if (constrict_count)
        {
            conditions.push_back(_condition_string(constrict_count, count,
                                                   {MB_UNSAFE, "constriction",
                                                    "constriction",
                                                    "constriction"}));
        }

        if (trample_count)
        {
            conditions.push_back(_condition_string(trample_count, count,
                                                   {MB_UNSAFE, "trample",
                                                    "trample", "trample"}));
        }

        if (drag_count)
        {
            conditions.push_back(_condition_string(drag_count, count,
                                                   {MB_UNSAFE, "drag",
                                                    "drag", "drag"}));
        }
    }

    for (auto& name : monster_info_flag_names)
    {
        if (_hide_moninfo_flag(name.flag))
            continue;
        int num = 0;
        for (int j = start; j < start+count; j++)
        {
            if (mi[j].is(name.flag))
                num++;
        }
        if (num && !name.short_singular.empty())
            conditions.push_back(_condition_string(num, count, name));
    }


    if (conditions.empty())
        return;

    desc += " ("
         + join_strings(conditions.begin(), conditions.end(), ", ") + ")";
}

monster_type monster_info::draconian_subspecies() const
{
    if (type == MONS_PLAYER_ILLUSION && mons_genus(type) == MONS_DRACONIAN)
        return species::to_mons_species(i_ghost.species);
    return ::draconian_subspecies(type, base_type);
}

const char *monster_info::pronoun(pronoun_type variant) const
{
    if (props.exists(MON_GENDER_KEY))
    {
        return decline_pronoun((gender_type)props[MON_GENDER_KEY].get_int(),
                               variant);
    }
    return mons_pronoun(type, variant, true);
}

bool monster_info::pronoun_plurality() const
{
    if (props.exists(MON_GENDER_KEY))
        return props[MON_GENDER_KEY].get_int() == GENDER_NEUTRAL;

    return mons_class_gender(type) == GENDER_NEUTRAL;
}

string description_for_ench(enchant_type type)
{
    const monster_info_flags *flag = map_find(trivial_ench_mb_mappings, type);
    if (!flag)
        return "";

    for (auto& name : monster_info_flag_names)
        if (name.flag == *flag)
            return name.long_singular;

    return "";
}

monster* monster_info::get_known_summoner() const
{
    // The MB_SUMMONED flag gates whether the monster should show as summoned.
    if (!is(MB_SUMMONED))
        return nullptr;

    monster* summoner = monster_by_mid(summoner_id);

    // Don't leak information about invisible summoners.
    if (!summoner || !you.aware_of(*summoner))
        return nullptr;

    // Don't leak the real Mara, if this happened to be made by them.
    // (Note: the fake ones never make illusions)
    if (summoner->type == MONS_MARA)
        return nullptr;

    return summoner;
}


bool monster_info::is_stationary() const
{
    return mons_class_is_stationary(type);
}

int monster_info::perception() const
{
    if (is(MB_CANT_SEE_YOU) || is(MB_BLIND))
        return 5;

    return monster_perception(hd, mintel, is(MB_SLEEPING) || is(MB_DORMANT));
}

bool monster_info::invisible_to_player() const
{
    return is(MB_KNOWN_INVIS) || is(MB_REMEMBERED_INVIS);
}
