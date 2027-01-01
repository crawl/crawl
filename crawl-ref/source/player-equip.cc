#include "AppHdr.h"

#include "player-equip.h"

#include <cmath>

#include "ability.h"
#include "act-iter.h"
#include "areas.h"
#include "artefact.h"
#include "art-enum.h"
#include "database.h"
#include "delay.h"
#include "english.h" // conjugate_verb
#include "env.h"
#include "god-abil.h"
#include "god-conduct.h"
#include "god-item.h"
#include "god-passive.h"
#include "hints.h"
#include "invent.h"
#include "item-name.h"
#include "item-prop.h"
#include "item-status-flag-type.h"
#include "items.h"
#include "item-use.h"
#include "libutil.h"
#include "macro.h" // command_to_string
#include "monster.h"
#include "message.h"
#include "mutation.h"
#include "nearby-danger.h"
#include "notes.h"
#include "output.h"
#include "player.h"
#include "player-notices.h"
#include "player-stats.h"
#include "religion.h"
#include "shopping.h"
#include "skills.h"
#include "sound.h"
#include "spl-clouds.h"
#include "spl-summoning.h"
#include "spl-transloc.h"
#include "stringutil.h"
#include "tag-version.h"
#include "transform.h"
#include "unwind.h"
#include "xom.h"

static bool _form_slots_apply(transformation form, bool count_default_form)
{
    return you.form == form
           || (count_default_form && you.default_form == form);
}

// Whether this slot is entirely banned, even if we have gear-granting items.
static bool _slot_is_banned(equipment_slot slot, string* reason = nullptr)
{
    switch (slot)
    {
    case SLOT_RING:
    case SLOT_AMULET:
        if (!you.has_mutation(MUT_NO_JEWELLERY))
            return false;

        if (reason)
        {
            *reason = slot == SLOT_RING ? "You can't wear any rings."
                                        : "You can't wear amulets.";
        }
        return true;

    default:
        return false;
    }
}

/**
 * Returns how many slots of a given type the player character currently has
 * (potentially accounting for additional slots granted by forms, mutations, and
 * items like the Macabre Finger).
 *
 * This does NOT care about whether these slots might be melded by the player's
 * current form. (ie: the player stills has a gloves slot while using Blade Form
 * - they just can't do anything with it.)
 *
 * @param slot              The equipment slot being checked.
 * @param zero_reason[out]  If there are no slots of the given type, and this is
 *                          non-null, it is set to the reason why there are 0.
 * @param count_melded_unrands    Whether to count slots granted by unrands which
 *                                are currently melded. (Defaults to false.)
 * @param count_items       Whether to count slots granted by items.
 *                          (Defaults to true.)
 * @param count_default_form Whether to count slots provided by our default
 *                           form if it is being overridden by a temporary
 *                           transformation. (Defaults to true.)
 *
 * @return The number of slots of the given type the player has.
 */
int player_equip_set::slot_count(equipment_slot slot, string* zero_reason,
                                 bool count_melded_unrands, bool count_items,
                                 bool count_default_form) const
{
// No innate slots of this type.
#define NO_SLOT(x) {if (count == 0) {if (zero_reason) { *zero_reason = x; }; return 0;}}

    if (_slot_is_banned(slot, zero_reason))
        return 0;

    size_type player_size = you.body_size(PSIZE_TORSO, true);
    int count = count_items ? item_granted_slot_count(slot, count_melded_unrands)
                            : 0;

    switch (slot)
    {

    case SLOT_WEAPON:
        if (you.has_mutation(MUT_NO_GRASPING))
            NO_SLOT("You can't wield any weapon.")
        else
            ++count;

        break;

    case SLOT_OFFHAND:
        if (you.has_mutation(MUT_MISSING_HAND))
        {
            if (you.has_innate_mutation(MUT_TENTACLE_ARMS))
                NO_SLOT("You need the rest of your tentacles for walking.")
            else
            {
                NO_SLOT(make_stringf("You'd need another %s to do that!",
                                        you.hand_name(false).c_str()))
            }
        }
        else if (you.has_mutation(MUT_NO_GRASPING))
            NO_SLOT("You can't hold anything in your paws.")
        // Coglins get a SLOT_WEAPON_OR_OFFHAND instead.
        else if (!you.has_mutation(MUT_WIELD_OFFHAND))
            ++count;

        break;

    case SLOT_WEAPON_OR_OFFHAND:
        if (you.has_mutation(MUT_WIELD_OFFHAND))
            ++count;

        break;

    case SLOT_BODY_ARMOUR:
        if (you.has_mutation(MUT_FORMLESS))
            NO_SLOT("You can't haunt something so large.")
        if (species::is_draconian(you.species))
        {
            NO_SLOT(make_stringf("Your wings%s won't fit in that.",
                                    you.has_mutation(MUT_BIG_WINGS)
                                    ? "" : ", even vestigial as they are,"))
        }
        else if (you.species == SP_OCTOPODE || you.has_mutation(MUT_NO_ARMOUR))
            NO_SLOT("You can't wear armour!")
        else
            ++count;

        break;

    // Hats versus helmets is handled elsewhere. If you can wear at least a hat,
    // this should be non-zero.
    case SLOT_HELMET:
        if (you.has_mutation(MUT_FORMLESS))
            NO_SLOT("You don't have a head.")
        else if (you.has_mutation(MUT_NO_ARMOUR))
            NO_SLOT("That is much too large for your head.")
        else if (_form_slots_apply(transformation::serpent, count_default_form))
            count += 2;
        else if (you.get_mutation_level(MUT_HORNS, false) >= 3)
            NO_SLOT("You can't wear any headgear with your large horns!")
        else if (you.get_mutation_level(MUT_ANTENNAE, false) >= 3)
            NO_SLOT("You can't wear any headgear with your large antennae!")
        else
            ++count;

        break;

    case SLOT_EXTERNAL_HELMET:
        // A hack: in serpent form, we do not count the melded unrand slot even
        // if asked to. This is because we will have moved any hat from it to
        // one of the serpent heads, so it is always empty, and we do not want
        // to count it for the purposes of ashed cursedness.
        if (you.form == transformation::serpent)
            return 0;
        return count;

    case SLOT_GLOVES:
        if (you.has_mutation(MUT_QUADRUMANOUS))
            ++count;

        if (you.has_mutation(MUT_FORMLESS))
            NO_SLOT("You don't have hands.")
        else if (player_size <= SIZE_LITTLE)
            NO_SLOT(make_stringf("Those are too big for your %s.", you.hand_name(true).c_str()))
        else if (player_size >= SIZE_LARGE)
            NO_SLOT(make_stringf("Those are too small for your %s.", you.hand_name(true).c_str()))
        else if (you.species == SP_OCTOPODE || you.has_mutation(MUT_NO_ARMOUR))
            NO_SLOT(make_stringf("Those can't fit on your %s.", you.hand_name(true).c_str()))
        else if (you.get_mutation_level(MUT_CLAWS, false) >= 3)
            NO_SLOT(make_stringf("Those can't fit over your huge %s.", you.hand_name(true).c_str()))
        else if (you.get_mutation_level(MUT_DEMONIC_TOUCH, false) >= 3)
            NO_SLOT("Your demonic touch would destroy those.")
        else
            ++count;

        break;

    case SLOT_BOOTS:
        if (species::wears_barding(you.species) || you.has_mutation(MUT_FORMLESS))
            NO_SLOT("You don't have any feet!")
        else if (player_size <= SIZE_LITTLE)
            NO_SLOT(make_stringf("Those are too big for your %s.", you.foot_name(true).c_str()))
        else if (player_size >= SIZE_LARGE)
            NO_SLOT(make_stringf("Those are too small for your %s.", you.foot_name(true).c_str()))
        else if (you.species == SP_OCTOPODE || you.has_mutation(MUT_NO_ARMOUR))
            NO_SLOT("You can't wear boots.")
        else if (you.get_mutation_level(MUT_HOOVES, false) >= 3)
            NO_SLOT("Your hooves can't fit into boots.")
        else if (you.get_mutation_level(MUT_TALONS, false) >= 3)
            NO_SLOT("Your talons can't fit into boots.")
        else if (you.has_mutation(MUT_FLOAT))
            NO_SLOT("You have no feet!")
        else
            ++count;

        break;

    case SLOT_BARDING:
        if (species::wears_barding(you.species)
            || _form_slots_apply(transformation::sphinx, count_default_form)
               && !you.has_mutation(MUT_NO_ARMOUR))
        {
            ++count;
        }
        else if (you.has_mutation(MUT_FORMLESS))
            NO_SLOT("You can't haunt something so large.")
        else
            NO_SLOT("You can't fit into that!")
        break;

    case SLOT_CLOAK:
        // If octopodes are allowed to wear bardings, then surely they can also
        // get a cloak, too.
        if (_form_slots_apply(transformation::sphinx, count_default_form)
            && !you.has_mutation(MUT_NO_ARMOUR))
        {
            ++count;
        }
        else if (you.has_mutation(MUT_FORMLESS))
            NO_SLOT("You don't have any shoulders.")
        else if (you.species == SP_OCTOPODE || you.has_mutation(MUT_NO_ARMOUR))
            NO_SLOT("You can't wear that.")
        else if (you.get_mutation_level(MUT_WEAKNESS_STINGER, false) >= 3)
            NO_SLOT("You can't wear that with your sharp stinger!")
        else
            ++count;

        break;

    case SLOT_RING:
    {
        int ring_count = 2;
        if (you.species == SP_OCTOPODE)
            ring_count = 8;

        if (you.has_mutation(MUT_MISSING_HAND))
            ring_count -= 1;

        count += ring_count;
        break;
    }

    case SLOT_AMULET:
        ++count;
        break;

    case SLOT_GIZMO:
        if (you.species != SP_COGLIN)
            NO_SLOT("You lack an exoframe to install that in.")
        else
            ++count;

        break;

    case SLOT_HAUNTED_AUX:
        if (you.has_mutation(MUT_FORMLESS))
            count += 6;

        break;

    case SLOT_TWOHANDER_ONLY:
        if (_form_slots_apply(transformation::fortress_crab, count_default_form))
            ++count;

        break;

    default:
        return 0;

    }

    return count;
#undef NO_SLOT
}

int get_player_equip_slot_count(equipment_slot slot, string* zero_reason,
                                bool count_melded_unrands, bool count_items,
                                bool count_default_form)
{
    return you.equipment.slot_count(slot, zero_reason, count_melded_unrands,
                                    count_items, count_default_form);
}

const static vector<equipment_slot> _flex_slots[] =
{
    {},
    {SLOT_WEAPON, SLOT_WEAPON_OR_OFFHAND},
    {SLOT_OFFHAND, SLOT_WEAPON_OR_OFFHAND},
    {SLOT_BODY_ARMOUR},
    {SLOT_HELMET, SLOT_EXTERNAL_HELMET, SLOT_HAUNTED_AUX},
    {SLOT_GLOVES, SLOT_HAUNTED_AUX},
    {SLOT_BOOTS, SLOT_HAUNTED_AUX},
    {SLOT_BARDING},
    {SLOT_CLOAK, SLOT_HAUNTED_AUX},
    {SLOT_RING},
    {SLOT_AMULET},
    {SLOT_GIZMO},

    {SLOT_WEAPON_OR_OFFHAND, SLOT_WEAPON, SLOT_OFFHAND},
    {SLOT_HAUNTED_AUX, SLOT_HELMET, SLOT_GLOVES, SLOT_BOOTS, SLOT_CLOAK},
    {SLOT_TWOHANDER_ONLY},
    {SLOT_EXTERNAL_HELMET},

    // NUM_EQUIP_SLOTS
    {},

    // 'Fake' slots (for querying purposes)

    // SLOT_LOWER_BODY
    {SLOT_BOOTS, SLOT_BARDING},

    // SLOT_ALL_ARMOUR
    {SLOT_BODY_ARMOUR, SLOT_HELMET, SLOT_EXTERNAL_HELMET, SLOT_GLOVES, SLOT_BOOTS, SLOT_BARDING,
     SLOT_CLOAK, SLOT_HAUNTED_AUX},

    // SLOT_ALL_AUX_ARMOUR
    {SLOT_HELMET, SLOT_EXTERNAL_HELMET, SLOT_GLOVES, SLOT_BOOTS, SLOT_BARDING, SLOT_CLOAK, SLOT_HAUNTED_AUX},

    // SLOT_ALL_JEWELLERY
    {SLOT_RING, SLOT_AMULET},

    // SLOT_ALL_EQUIPMENT
    {SLOT_WEAPON, SLOT_OFFHAND, SLOT_BODY_ARMOUR, SLOT_HELMET, SLOT_EXTERNAL_HELMET,
     SLOT_GLOVES, SLOT_BOOTS, SLOT_BARDING, SLOT_CLOAK, SLOT_RING, SLOT_AMULET, SLOT_GIZMO,
     SLOT_WEAPON_OR_OFFHAND, SLOT_HAUNTED_AUX},

    // SLOT_WEAPON_STRICT
    {SLOT_WEAPON},

    // SLOT_TWOHANDER_OFFHAND
    {SLOT_OFFHAND, SLOT_WEAPON_OR_OFFHAND, SLOT_TWOHANDER_ONLY},
};

const vector<equipment_slot>& get_alternate_slots(equipment_slot slot)
{
    ASSERT(slot < END_OF_SLOTS && slot >= SLOT_UNUSED);
    return _flex_slots[slot];
}

player_equip_set::player_equip_set()
{
    num_slots.init(SLOT_UNUSED);
    items.clear();
    unrand_active.init(false);
    artprop_cache.init(0);
    armour_egos.init(0);
    gizmo_egos.init(false);
    do_unrand_reacts = 0;
    do_unrand_death_effects = 0;
}

int player_equip_set::wearing_ego(object_class_type obj_type, int ego) const
{
    if (obj_type == OBJ_ARMOUR)
        return armour_egos[ego];
    else if (obj_type == OBJ_GIZMOS)
        return gizmo_egos[ego];

    int total = 0;
    for (const player_equip_entry& entry : items)
    {
        if (entry.slot == SLOT_UNUSED || entry.is_overflow || entry.melded)
            continue;

        item_def& item = you.inv[entry.item];
        if (item.base_type == obj_type)
        {
            switch (obj_type)
            {
                case OBJ_WEAPONS:
                    if (get_weapon_brand(item) == ego)
                        ++total;
                    break;

                default:
                    if (item.brand == ego)
                        ++total;
            }
        }
    }

    return total;
}

int player_equip_set::wearing(object_class_type obj_type, int sub_type,
                              bool count_plus, bool check_attunement) const
{
    int total = 0;

    for (const player_equip_entry& entry : items)
    {
        if (entry.slot == SLOT_UNUSED || entry.is_overflow || entry.melded
            || (check_attunement && !entry.attuned))
        {
            continue;
        }

        item_def& item = entry.get_item();
        if (item.base_type != obj_type || item.sub_type != sub_type)
            continue;

        if (count_plus)
            total += item.plus;
        else
            total += 1;
    }

    return total;
}

int player_equip_set::get_artprop(artefact_prop_type prop) const
{
    return artprop_cache[prop];
}

item_def& player_equip_entry::get_item() const
{
    ASSERT(slot != SLOT_UNUSED);

    return you.inv[item];
}

player_equip_entry::player_equip_entry(item_def& _item, equipment_slot _slot,
                                       bool _is_overflow) :
    slot(_slot), melded(false), attuned(false), is_overflow(_is_overflow)
{
    ASSERT(in_inventory(_item));
    item = _item.link;
}

player_equip_entry::player_equip_entry(int _item, equipment_slot _slot,
                                       bool _melded, bool _attuned,
                                       bool _is_overflow) :
    item(_item), slot(_slot), melded(_melded), attuned(_attuned), is_overflow(_is_overflow)
{}

bool slot_is_melded(equipment_slot slot)
{
    return get_form()->slot_is_blocked(slot)
                || you.fishtail && slot == SLOT_BOOTS;
}

/**
 * How many slots of a given type our equipped gear is granting us.
 *
 * @param slot          The type of slot being counted.
 * @param count_melded  Whether to count slots granted by gear which is itself
 *                      currently melded.
 */
int player_equip_set::item_granted_slot_count(equipment_slot slot,
                                              bool count_melded) const
{
    int count = 0;
    for (const player_equip_entry& entry : items)
    {
        if (entry.is_overflow || !count_melded && entry.melded)
            continue;

        for (const granted_slot& granted : item_granted_slots(entry.get_item()))
        {
            if (granted.slot == slot)
                count += granted.count;
        }
    }

    return count;
}

int player_equip_set::unmelded_slot_count(equipment_slot slot) const
{
    if (_slot_is_banned(slot))
        return 0;

    // Slots which are independent from items.
    int count = slot_is_melded(slot)
                    ? 0 : slot_count(slot, nullptr, false, false, false);

    // Plus whatever our unmelded gear is granting us.
    return count + item_granted_slot_count(slot, false);
}

static string _no_hard_helmet_reason(bool count_default_form)
{
    const size_type player_size = you.body_size(PSIZE_TORSO, true);
    // Serpents can wear helmets even if the player otherwise could not, since
    // we suppress horns.
    if (you.form == transformation::serpent
        || (count_default_form && you.default_form == transformation::serpent))
    {
        return "";
    }
    if (player_size >= SIZE_LARGE)
        return "This helmet is too small for your head.";
    else if (player_size <= SIZE_LITTLE)
        return "This helmet is too large for your head.";
    else if (species::is_draconian(you.species))
        return "You can't wear that with your reptilian head.";
    else if (you.species == SP_OCTOPODE)
         return "You can't wear that!";
    else if (you.has_mutation(MUT_HORNS, false))
        return "You can't fit that over your horns.";
    else if (you.has_mutation(MUT_ANTENNAE, false))
        return "You can't fit that over your antennae.";
    else if (you.has_mutation(MUT_BEAK, false))
        return "You can't fit that over your beak.";
    return "";
}

bool unfitting_hard_helmet(const item_def &item, bool count_default_form)
{
    return is_hard_helmet(item) && !_no_hard_helmet_reason(count_default_form).empty();
}

/**
 * Returns whether the player is capable of wearing a given item.
 *
 * This does not consider cursed items occupying the relevant slots (or
 * two-handers blocking the shield slot) but *will* consider new slots gained by
 * whatever form the player is currently in).
 *
 * In general, get_player_equip_slot_count() should account for cases where no
 * item of a given slot can be equipped, while cases where only a subset of them
 * can should go through here.
 *
 * @param item              The item being checked.
 * @param temp              If true, include temporary restrictions like those
 *                          from the player's form and aspects of the item that
 *                          could one day change (e.g. the brand). Religion
 *                          is treated as permanent.
 * @param veto_reason[out]  If the player cannot use this item, and this is
 *                          non-null, it is set to the reason why they can't.
 * @param god_forbids[out]  If the player cannot use this item, set to whether
 *                          the reason is god-based.
 *
 * @return True if the player is capable of theoretically wearing this item.
 */
bool can_equip_item(const item_def& item, bool temp, string* veto_reason,
                    bool *god_forbids)
{
#define NO_EQUIP(x) {if (veto_reason) { *veto_reason = x; }; return 0;}

    if (god_forbids)
        *god_forbids = false;
    if (!item_type_is_equipment(item.base_type))
        NO_EQUIP("That isn't an equippable item.")

    // Your god won't let you make use of gear they abhor.
    if (god_forbids_item(item, temp))
    {
        if (god_forbids)
            *god_forbids = true;
        NO_EQUIP(make_stringf("%s forbids the use of this item.",
                              uppercase_first(god_name(you.religion)).c_str()))
    }

    vector<equipment_slot> slots = get_all_item_slots(item);

    // For each base slot that this item strictly requires, check if the player
    // has at least one of the equivalent slots.
    for (equipment_slot slot : slots)
    {
        const vector<equipment_slot>& flex = get_alternate_slots(slot);
        bool found_slot = false;
        for (equipment_slot alt_slot : flex)
        {
            // If we don't have this slot, veto_reason will be set here.
            if (get_player_equip_slot_count(alt_slot, veto_reason, true))
            {
                if (temp && you.equipment.unmelded_slot_count(alt_slot) == 0)
                {
                    // Note that this slot is blocked due to transformation, in
                    // the likely case that no other compatible slot exists.
                    if (veto_reason)
                        *veto_reason = "You can't equip that in your current form.";
                }
                else if (alt_slot == SLOT_HELMET && unfitting_hard_helmet(item, !temp))
                {
                    // This covers the case where we have a helmet slot which
                    // fits a hard helmet, but it is temporarily covered with
                    // horns - e.g. a serpent in flux form with horns 1.
                    if (veto_reason)
                        *veto_reason = _no_hard_helmet_reason(!temp);
                }
                else
                {
                    found_slot = true;
                    // Clear any veto reason an earlier slot populated.
                    if (veto_reason)
                        *veto_reason = "";
                    break;
                }
            }
        }

        // Didn't find any suitable slot.
        if (!found_slot)
        {
            if (veto_reason && veto_reason->empty() && is_hard_helmet(item))
                *veto_reason = _no_hard_helmet_reason(!temp);
            return false;
        }
    }

    // Now that we know that the player has access to a slot of an appropriate
    // type, is there some *other* reason they cannot wear this item?
    if (item.base_type == OBJ_ARMOUR)
    {
        const size_type player_size = you.body_size(PSIZE_TORSO, !temp);
        const equipment_slot slot = get_armour_slot(static_cast<armour_type>(item.sub_type));
        if (slot == SLOT_BODY_ARMOUR || slot == SLOT_OFFHAND)
        {
            int bad_size = fit_armour_size(item, player_size);
            if (bad_size != 0)
            {
                NO_EQUIP(make_stringf("That is too %s for you to equip!",
                                            (bad_size > 0) ? "large" : "small"))
            }
        }
    }
    else if (item.base_type == OBJ_WEAPONS)
    {
        const size_type bsize = you.body_size(PSIZE_TORSO, !temp);
        if (is_weapon_too_large(item, bsize)
            && !you.has_mutation(MUT_QUADRUMANOUS))
        {
            NO_EQUIP("That's too large for you to wield.");
        }
    }

    return true;
#undef NO_EQUIP
}

void player_equip_set::update()
{
    unrand_active.reset();
    artprop_cache.init(0);
    armour_egos.init(0);
    gizmo_egos.init(false);

    artefact_properties_t artprops;
    for (const player_equip_entry& entry : items)
    {
        // Skip overflow items (but we must at least take a peek at melded ones,
        // in case we need to set unrand tracking flags).
        if (entry.is_overflow)
            continue;

        const item_def& item = entry.get_item();

        if (!entry.melded)
        {
            if (item.base_type == OBJ_ARMOUR)
            {
                armour_egos[get_armour_ego_type(item)] += 1;
                // Put armour type properties directly into the artprop cache (eg: dragon armour resists)
                populate_armour_intrinsic_artps(static_cast<armour_type>(item.sub_type), artprop_cache);

                if (you.form == transformation::fortress_crab
                    && get_armour_slot(item) == SLOT_BODY_ARMOUR)
                {
                    armour_egos[get_armour_ego_type(item)] += 1;
                    populate_armour_intrinsic_artps(static_cast<armour_type>(item.sub_type), artprop_cache);
                }
            }
            else if (item.base_type == OBJ_GIZMOS)
                gizmo_egos[item.brand] = true;
        }

        if (is_artefact(item))
        {
            if (is_unrandom_artefact(item))
            {
                unrand_equipped.set(item.unrand_idx - UNRAND_START);
                if (!entry.melded)
                    unrand_active.set(item.unrand_idx - UNRAND_START);
            }

            if (!entry.melded)
            {
                artefact_properties(item, artprops);

                for (int j = 0; j < (int)artprops.size(); ++j)
                    artprop_cache[j] += artprops[j];

                if (you.form == transformation::fortress_crab
                    && item.base_type == OBJ_ARMOUR
                    && get_armour_slot(item) == SLOT_BODY_ARMOUR)
                {

                    for (int j = 0; j < (int)artprops.size(); ++j)
                        artprop_cache[j] += artprops[j];
                }
            }
        }
    }

    if (you.active_talisman() && is_artefact(*you.active_talisman())
        && you.form == you.default_form)
    {
        artefact_properties(*you.active_talisman(), artprops);

        for (int j = 0; j < (int)artprops.size(); ++j)
            artprop_cache[j] += artprops[j];
    }

    for (int i = SLOT_UNUSED; i < NUM_EQUIP_SLOTS; ++i)
    {
        num_slots[i] = slot_count(static_cast<equipment_slot>(i), nullptr,
                                  true);
    }
}

// This is an ordering of slots such that every slot of every item-granter
// comes before the item it grants. If we ever don't have such an order, then
// we could have a granting loop, which is illegal.
static const vector<equipment_slot>& _dag_ordered_slots()
{
    static const vector<equipment_slot> ret = {
        // Never granted.
        SLOT_WEAPON, SLOT_OFFHAND, SLOT_BODY_ARMOUR, SLOT_BOOTS, SLOT_BARDING,
        SLOT_GIZMO, SLOT_WEAPON_OR_OFFHAND, SLOT_HAUNTED_AUX,
        SLOT_TWOHANDER_ONLY, SLOT_CLOAK,
        // One-hop grantees. Count external helmets as granted because of hat
        // swapping trickery.
        SLOT_HELMET, SLOT_EXTERNAL_HELMET, SLOT_AMULET, SLOT_GLOVES,
        // Two-hop grantees.
        SLOT_RING,
    };
    ASSERT(ret.size() == NUM_EQUIP_SLOTS - SLOT_FIRST_STANDARD);
    return ret;
}

// Meld a single equipment slot.
//
// This is for transformations like fishtail, which don't take responsibility
// for the entire form and should preserve the meldedness of other items. It
// assumes that the slot is neither granted by nor granting another slot.
bool player_equip_set::meld_slot(equipment_slot slot)
{
    vector<item_def*> melded;
    for (player_equip_entry& entry : items)
    {
        if (entry.slot != slot || entry.melded)
            continue;

        melded.push_back(&entry.get_item());

        for (player_equip_entry& other : items)
            if (other.item == entry.item)
                other.melded = true;
    }

    update();
    handle_melding(melded);

    return !melded.empty();
}

// Unmeld a single equipment slot.
//
// This is for transformations like fishtail, which don't take responsibility
// for the entire form and should preserve the meldedness of other items. It
// assumes that the slot is not granting another slot; no chain melding.
bool player_equip_set::unmeld_slot(equipment_slot slot)
{
    vector<item_def*> unmelded;
    for (player_equip_entry& entry : items)
    {
        if (entry.slot != slot || !entry.melded)
            continue;

        // Every slot this item occupies must have an unmelded slot for it.
        bool still_blocked = false;
        for (const player_equip_entry& other : items)
        {
            if (other.item != entry.item)
                continue;

            int in_use = 0;
            for (const player_equip_entry& rival : items)
            {
                if (rival.slot == other.slot && !rival.melded
                    && rival.item != entry.item)
                {
                    ++in_use;
                }
            }

            if (in_use >= unmelded_slot_count(other.slot))
                still_blocked = true;
        }

        if (still_blocked)
            continue;

        unmelded.push_back(&entry.get_item());

        for (player_equip_entry& other : items)
            if (other.item == entry.item)
                other.melded = false;
    }

    update();
    handle_unmelding(unmelded);

    return !unmelded.empty();
}

/**
 * Melds and unmelds equipment for a new form.
 *
 * This recomputes the legal state from scratch: everything unmelds, and then
 * whatever no longer fits melds again.
 *
 * Any items that no longer fit at all will be left equipped - this can only
 * happen when exiting a form which grants slots. The caller should follow up
 * by using get_forced_removal_list to deal with the extra items.
 *
 * @param target         The form being entered, which may not be the form the
 *                       player is in yet: gear is melded before the change so
 *                       that unequip effects happen while we are still
 *                       ourselves.
 * @param skip_effects   If true, no message will be printed about doing any of
 *                       this, and no equip/unequip effects will be processed.
 */
void player_equip_set::reconcile_form_change(transformation target,
                                             bool skip_effects)
{
    // First unmeld everything.
    player_equip_set scratch = *this;
    for (player_equip_entry& entry : scratch.items)
        entry.melded = false;

    // An order that guarantees we examine every item-granting item before the
    // item it grants.
    const vector<equipment_slot>& order = _dag_ordered_slots();

    // Temporarily change form for the melding calculation.
    {
        unwind_var<transformation> unwind_form(you.form, target);

        for (equipment_slot slot : order)
        {
            const int usable = scratch.unmelded_slot_count(slot);

            const int total = scratch.slot_count(slot, nullptr, true);
            const int meldable = total - usable;

            ASSERT(meldable >= 0);

            if (slot == SLOT_HELMET)
                scratch.maybe_reseat_headgear();

            vector<player_equip_entry*> occupants;
            for (player_equip_entry& entry : scratch.items)
            {
                if (entry.slot == slot && !entry.melded)
                {
                    // Meld helmets that we can't use, but could in our default
                    // form, e.g. for serpents in flux form with horns 1.
                    if (entry.slot == SLOT_HELMET
                        && unfitting_hard_helmet(entry.get_item(), false)
                        && !unfitting_hard_helmet(entry.get_item(), true))
                    {
                        entry.melded = true;
                    }
                    else
                        occupants.push_back(&entry);
                }
            }

            // Take from the end, so that the gear put on most recently is the
            // gear that melds.
            for (int i = (int)occupants.size() - 1; i >= usable; --i)
            {
                // No room to meld these - they will be left equipped without
                // space, and the caller has to deal with them.
                if (i - usable >= meldable)
                    continue;

                for (player_equip_entry& entry : scratch.items)
                {
                    if (entry.item == occupants[i]->item)
                        entry.melded = true;
                }
            }
        }
    }

    // Gather what changed.
    vector<item_def*> melded;
    vector<item_def*> unmelded;
    for (equipment_slot slot : order)
    {
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (items[i].slot != slot || items[i].is_overflow
                || scratch.items[i].melded == items[i].melded)
            {
                continue;
            }

            if (scratch.items[i].melded)
                melded.push_back(&items[i].get_item());
            else
                unmelded.push_back(&items[i].get_item());
        }
    }

    // Now do the actual melding.
    for (size_t i = 0; i < items.size(); ++i)
    {
        items[i].melded = scratch.items[i].melded;
        // Helmets may have jumped slots.
        items[i].slot = scratch.items[i].slot;
    }

    update();

    if (skip_effects)
        return;

    handle_melding(melded);
    handle_unmelding(unmelded);
}

/**
 * Attempts to find the most specific open slot that a given item could be
 * equipped in, possibly filling in a vector of items that could be swapped out
 * to make room for this.
 *
 * Assumes that the passed item is equippable by the player.
 *
 * @param item             The item we're trying to equip.
 *
 * @param[out] requires_replace  True if there is no appropriate empty slot,
 *                               but there are slots with items that could be
 *                               removed to make room for this item.
 *
 * @param ignore_curses    If true, treats cursed items as they were removable.
 *                         (Used for equipment preview, so that it can display
 *                         proper stats from swapping them out.)
 *
 * @return  The type of open slot this item could be equipped in. If none exists,
 *          will return SLOT_UNUSED instead.
 *
 *          Important: in cases of items that occupy more than one slot, this
 *          may return a specific slot even though items must still be removed
 *          to be able to equip this! Only a slot *and* requires_replace set
 *          to false can be interpreted as 'no further action needed to equip
 *          this'.
 */
equipment_slot player_equip_set::find_slot_to_equip_item(const item_def& item,
                                                      bool& requires_replace,
                                                      bool ignore_curses) const
{
    requires_replace = false;
    vector<equipment_slot> slots = get_all_item_slots(item);
    if (slots.size() == 1u)
    {
        equipment_slot free_slot = find_free_compatible_slot(slots[0]);
        if (free_slot != SLOT_UNUSED)
            return free_slot;

        vector<item_def*> to_replace;
        find_removable_items_for_slot(slots[0], to_replace, ignore_curses,
                                      false);
        requires_replace = !to_replace.empty();
        return SLOT_UNUSED;
    }

    vector<item_def*> to_replace;
    player_equip_set equipment = *this;
    equipment_slot ret = SLOT_UNUSED;

    // Slots this item has already been given, which are no longer free for the
    // rest of it.
    FixedVector<int, NUM_EQUIP_SLOTS> claimed;
    claimed.init(0);

    for (size_t i = 0; i < slots.size(); ++i)
    {
        equipment_slot slot = equipment.find_free_compatible_slot(slots[i],
                                                                  &claimed);
        if (slot == SLOT_UNUSED)
        {
            equipment.find_removable_items_for_slot(slots[i], to_replace,
                                                    ignore_curses, false);
        }

        // If a slot is unavailable and there is nothing the player could
        // remove to change that fact, we must abort completely.
        if (slot == SLOT_UNUSED && to_replace.empty())
        {
            requires_replace = false;
            return SLOT_UNUSED;
        }

        // Save this result to return, if it is possible to fill other slots.
        if (i == 0)
            ret = slot;

        // Track that this slot was used (to handle the case of multi-slot
        // items competing for the same flex slot, such as poltergeists wearing
        // the Fungal Fisticloak).
        if (slot != SLOT_UNUSED)
            ++claimed[slot];

        // If we had to remove an item to free this slot, remove it from the
        // equipment now so that we don't remove the same item again if we need
        // another slot of the same type (e.g. the Fungal Fisticloak needs two
        // aux slots on poltergeists).
        if (!to_replace.empty())
        {
            equipment.remove(*to_replace[0]);
            to_replace.clear();
            requires_replace = true;
        }
    }

    return ret;
}

equipment_slot player_equip_set::find_free_compatible_slot(equipment_slot base_slot,
                       const FixedVector<int, NUM_EQUIP_SLOTS>* claimed) const
{
    const vector<equipment_slot>& slots = get_alternate_slots(base_slot);
    for (equipment_slot slot : slots)
    {
        const int usable = unmelded_slot_count(slot);

        // Skip slots the player doesn't have at all.
        if (usable == 0)
            continue;

        // Otherwise, iterate all slots of this type and see if one is free.
        int in_use = claimed ? (*claimed)[slot] : 0;
        int occupied = in_use;
        for (const player_equip_entry& entry : items)
        {
            if (entry.slot != slot)
                continue;

            ++occupied;
            if (!entry.melded)
                ++in_use;
        }

        // To have a free slot, we need both:
        // - Not all unmelded slots are full of unmelded items
        // - Not all slots are full of items
        // The latter covers the case where a melded item has an overflow slot
        // which blocks an unmelded slot.
        const int total = slot_count(slot, nullptr, true);
        if (in_use < usable && occupied < total)
            return slot;
    }
    return SLOT_UNUSED;
}

void player_equip_set::find_removable_items_for_slot(equipment_slot base_slot,
                                                 vector<item_def*>& to_replace,
                                                 bool ignore_curses,
                                                 bool quiet) const
{
    item_def* cursed_item = nullptr;
    item_def* melded_item = nullptr;
    bool found_item = false;
    const vector<equipment_slot>& slots = get_alternate_slots(base_slot);
    for (equipment_slot slot : slots)
    {
        for (const player_equip_entry& entry : items)
        {
            if (entry.slot == slot)
            {
                item_def& item = entry.get_item();

                // Note any cursed/melded item we find, in case *all* the items
                // we find are cursed/melded and we want to report this.
                if (entry.melded)
                    melded_item = &item;
                else if (!ignore_curses && item.cursed())
                    cursed_item = &item;
                // Otherwise, add this as a candidate to replace.
                else
                {
                    // If this is an overflow entry, make sure we didn't add
                    // the same item earlier (to prevent asking the player to
                    // choose between [item A] and [item A])
                    bool found_identical = false;
                    if (entry.is_overflow)
                    {
                        for (item_def* check : to_replace)
                            if (check == &item)
                            {
                                found_identical = true;
                                break;
                            }
                    }

                    if (!found_identical)
                    {
                        found_item = true;
                        to_replace.push_back(&item);
                    }
                }
            }
        }
    }

    if (!quiet && !found_item)
    {
        if (cursed_item)
        {
            mprf(MSGCH_PROMPT, "%s is chained to your body!",
                 cursed_item->name(DESC_YOUR).c_str());
        }
        else if (melded_item)
        {
            mprf(MSGCH_PROMPT, "%s is melded into your body!",
                 melded_item->name(DESC_YOUR).c_str());
        }
    }
}

/**
 * Given a set of items being removed, tests whether a given equipment slot
 * type will be overfull after they are all removed.
 *
 * @param slot              The slot type to check.
 * @param to_replace[out]   If removing the item will cause this slot to
 *                          overflow, a vector of all removable items in that
 *                          slot type will be added to this vector.
 * @param cursed_okay       True if cursed items are considered okay to remove
 *                          (generally because this is called by someone looking
 *                          to meld rather than remove them).
 * @param already_removing  The set of items being removed.
 * @param melded            Whether we are accounting for melded slots and the
 *                          melded gear in them, rather than for the slots we
 *                          can actually use. Losing a slot granted by a melded
 *                          item (or one our form melds) costs us a melded slot,
 *                          and only melded gear can vacate one of those.
 *
 * @return How many occupants of the slot must still be removed. If this is
 *         non-zero and to_replace is still empty, that means there are *no*
 *         valid candidates to remove, despite needing to do so (almost
 *         certainly because every occupant of the slot is cursed.)
 */
int needs_chain_removal(equipment_slot slot, vector<item_def*>& to_replace,
                        bool cursed_okay,
                        const vector<item_def*>& already_removing, bool melded)
{
    unwind_var<player_equip_set> unwind_eq(you.equipment);
    for (item_def* removing : already_removing)
        you.equipment.remove(*removing);
    // Move hats off the skull.
    you.equipment.maybe_reseat_headgear();

    const int usable = you.equipment.unmelded_slot_count(slot);
    const int new_num_slots = melded
                              ? get_player_equip_slot_count(slot, nullptr, true)
                                - usable
                              : usable;

    // If we are removing the skull of zonguldrok, allow removing a main hat
    // instead, if our skull hat can fit in its slot. Do this first so that we
    // prefer to remove the hat on the skull if there is no choice.
    if (slot == SLOT_EXTERNAL_HELMET)
    {
        const player_equip_entry *skull_hat = nullptr;
        for (const player_equip_entry& entry : you.equipment.items)
        {
            if (entry.slot == SLOT_EXTERNAL_HELMET)
                skull_hat = &entry;
        }
        if (skull_hat)
        {
            for (const player_equip_entry& entry : you.equipment.items)
            {
                if (entry.slot != SLOT_HELMET || entry.melded != melded)
                    continue;
                if (you.equipment.headgear_fits_in_other_slot(*skull_hat, &entry))
                {
                    item_def& eq = entry.get_item();
                    if (cursed_okay || !eq.cursed())
                        to_replace.push_back(&eq);
                }
            }
        }
    }
    int count = 0;
    for (const player_equip_entry& entry : you.equipment.items)
    {
        if (entry.slot != slot || entry.melded != melded)
            continue;

        ++count;

        item_def& eq = entry.get_item();
        if (cursed_okay || !eq.cursed())
            to_replace.push_back(&eq);
    }

    return count - new_num_slots;
}

// Sorter function to be used by get_forced_removal_list()
// ie: prefer to remove items without direct removal penalties, when possible.
static bool _forced_removal_goodness(player_equip_entry* entry1, player_equip_entry* entry2)
{
    const item_def& item1 = entry1->get_item();
    const item_def& item2 = entry2->get_item();

    if (item1.cursed())
        return false;
    else if (item2.cursed())
        return true;
    else if (is_artefact(item1) && artefact_property(item1, ARTP_FRAGILE))
        return false;
    else if (is_artefact(item2) && artefact_property(item2, ARTP_FRAGILE))
        return true;
    else if (is_artefact(item1) && (artefact_property(item1, ARTP_CONTAM)
                                    || artefact_property(item1, ARTP_DRAIN)
                                    || artefact_property(item1, ARTP_BANE)))
    {
        return false;
    }
    else if (is_artefact(item2) && (artefact_property(item2, ARTP_CONTAM)
                                    || artefact_property(item2, ARTP_DRAIN)
                                    || artefact_property(item2, ARTP_BANE)))
    {
        return true;
    }

    return false;
}

static void _add_forced_removals(vector<player_equip_entry*>& candidates,
                                 int num_to_remove,
                                 vector<item_def*>& to_remove)
{
    if (num_to_remove <= 0)
        return;

    // We have more items than we need to remove, so try to pick the
    // 'least bad' in a very coarse way.
    if (num_to_remove < (int)candidates.size())
        sort(candidates.begin(), candidates.end(), _forced_removal_goodness);

    for (int i = 0; i < num_to_remove; ++i)
        to_remove.push_back(&candidates[i]->get_item());
}

/**
 * Returns a list of all items that might need to be forced off the player due
 * to a decrease their number of equipment slots (or hat/helmet eligability) for
 * reasons outside their control.
 *
 * If the player has multiple items in a given slot that they've lost, and they
 * do not need to remove all of them, this function will prefer non-cursed items
 * and then items without things like {Contam} or {Fragile}. Otherwise, it will
 * pick the first it sees.
 *
 * @param num_direct[out]    If non-null, set to the number of items removed
 *                           directly (ie: the leading entries of the returned
 *                           vector); the rest are due to lost slots.
 *
 * @return A vector of references to all items that must be removed for the
 *         player's current state to become valid again.
 */
vector<item_def*> player_equip_set::get_forced_removal_list(size_t* num_direct)
{
    vector<item_def*> to_remove;

    // First, see if any items have become unwearable for non-slot reasons
    // (eg: horns 1 blocking a helmet). These *must* all be removed.
    for (const player_equip_entry& entry : items)
    {
        if (!can_equip_item(entry.get_item())
            || (entry.slot == SLOT_HELMET && unfitting_hard_helmet(entry.get_item())))
        {
            // But check that this isn't a duplicate one.
            item_def* item = &entry.get_item();
            if (find(to_remove.begin(), to_remove.end(), item) == to_remove.end())
                to_remove.push_back(&entry.get_item());
        }
    }

    // Next, calculate our new slot count and compare to see if we need to lose
    // any items for that reason.
    FixedVector<int, NUM_EQUIP_SLOTS> new_num_slots;
    for (int i = SLOT_UNUSED; i < NUM_EQUIP_SLOTS; ++i)
    {
        new_num_slots[i] = slot_count(static_cast<equipment_slot>(i), nullptr,
                                      true);
    }

    for (int i = SLOT_UNUSED; i < NUM_EQUIP_SLOTS; ++i)
    {
        const equipment_slot slot = static_cast<equipment_slot>(i);

        vector<player_equip_entry*> unmelded;
        vector<player_equip_entry*> melded;
        for (player_equip_entry& entry : items)
        {
            item_def* item = &entry.get_item();
            if (find(to_remove.begin(), to_remove.end(), item) != to_remove.end())
                continue;
            if (entry.slot == slot)
                (entry.melded ? melded : unmelded).push_back(&entry);
        }

        // We must drop unmelded items that don't fit in unmelded slots, and
        // any further melded items to make everything fit in all the slots.
        const int drop_unmelded = max(0, (int)unmelded.size()
                                         - unmelded_slot_count(slot));
        const int drop_melded = max(0, (int)unmelded.size() - drop_unmelded
                                       + (int)melded.size() - new_num_slots[i]);

        _add_forced_removals(unmelded, drop_unmelded, to_remove);
        _add_forced_removals(melded, drop_melded, to_remove);
    }

    if (num_direct)
        *num_direct = to_remove.size();

    // Handle removals of items that occupy slots we are now missing.
    handle_chain_removal(to_remove, false);

    return to_remove;
}

void player_equip_set::add(item_def& item, equipment_slot slot)
{
    ASSERT(slot != SLOT_UNUSED);

    items.emplace_back(item, slot);

    // Any slots past the first must be overflow slots, so place an overflow
    // entry for this item in all of them.
    vector<equipment_slot> slots = get_all_item_slots(item);
    if (slots.size() > 1)
    {
        for (size_t i = 1; i < slots.size(); ++i)
        {
            // Use a slot with room if possible, falling back to a slot we have
            // one of.
            equipment_slot overflow_slot = find_free_compatible_slot(slots[i]);
            if (overflow_slot == SLOT_UNUSED)
            {
                const vector<equipment_slot>& alt_slots = get_alternate_slots(slots[i]);
                for (equipment_slot _slot : alt_slots)
                {
                    if (num_slots[_slot] == 0)
                        continue;
                    else
                    {
                        overflow_slot = _slot;
                        break;
                    }

                }
            }
            items.emplace_back(item, overflow_slot, true);
        }
    }

    if (is_unrandom_artefact(item))
    {
        const unrandart_entry *entry = get_unrand_entry(item.unrand_idx);

        if (entry->world_reacts_func)
            ++do_unrand_reacts;
        if (entry->death_effects)
            ++do_unrand_death_effects;
    }
}

void player_equip_set::remove(const item_def& item)
{
    for (int i = (int)items.size() - 1; i >= 0; --i)
    {
        // Preserve order to avoid swapping Coglin weapons display order.
        if (items[i].item == item.link)
            items.erase(items.begin() + i);
    }

    if (is_unrandom_artefact(item))
    {
        const unrandart_entry *entry = get_unrand_entry(item.unrand_idx);

        if (entry->world_reacts_func)
            --do_unrand_reacts;
        if (entry->death_effects)
            --do_unrand_death_effects;

        unrand_equipped.set(item.unrand_idx - UNRAND_START, false);
        unrand_active.set(item.unrand_idx - UNRAND_START, false);
    }
}

// Returns the primary slot an item is equipped in (or SLOT_UNUSED if it is not
// equipped at all.)
equipment_slot player_equip_set::find_equipped_slot(const item_def& item) const
{
    for (const player_equip_entry& entry : items)
    {
        if (entry.item == item.link && !entry.is_overflow)
            return entry.slot;
    }

    return SLOT_UNUSED;
}

// Finds a slot occupied by old_item that is a valid place to equip new_item.
// (This is used for overflow items, which may be blocking another piece of gear
// without their own primary slot being suitable for that gear.)
equipment_slot player_equip_set::find_compatible_occupied_slot(const item_def& old_item,
                                                               const item_def& new_item) const
{
    const vector<equipment_slot>& good_slots = get_alternate_slots(get_all_item_slots(new_item)[0]);
    for (const player_equip_entry& entry : items)
        if (entry.item == old_item.link)
            for (equipment_slot slot : good_slots)
                if (entry.slot == slot)
                    return slot;

    return SLOT_UNUSED;
}

bool player_equip_set::has_compatible_slot(equipment_slot slot, bool include_form) const
{
    // Check the exact slot first.
    if (num_slots[slot] > 0 && (!include_form || unmelded_slot_count(slot) != 0))
        return true;

    // Now look for compatible alternative slots.
    const vector<equipment_slot>& alt_slots = get_alternate_slots(slot);
    for (const auto& alt_slot : alt_slots)
        if (num_slots[alt_slot] > 0 && (!include_form || unmelded_slot_count(alt_slot) != 0))
            return true;

    return false;
}

bool player_equip_set::is_melded(const item_def& item)
{
    for (const player_equip_entry& entry : items)
    {
        if (entry.item == item.link)
            return entry.melded;
    }

    return false;
}

void player_equip_set::handle_melding(const vector<item_def*>& to_meld)
{
    if (to_meld.empty())
        return;

    // Print a message.
    vector<string> meld_msg;
    for (item_def* meld_item : to_meld)
        meld_msg.emplace_back(meld_item->name(DESC_PLAIN));

    mprf("Your %s meld%s into your body.",
            comma_separated_line(meld_msg.begin(), meld_msg.end()).c_str(),
            meld_msg.size() > 1 ? "" : "s");

    // Now, simultaneously do unequip effects for all melded items.
    for (item_def* meld_item : to_meld)
        unequip_effect(meld_item->link, true, true, false, true);
}

void player_equip_set::handle_unmelding(const vector<item_def*>& to_unmeld)
{
    if (to_unmeld.empty())
        return;

    // Print a message.
    vector<string> unmeld_msg;
    for (item_def* unmeld_item : to_unmeld)
        unmeld_msg.emplace_back(unmeld_item->name(DESC_PLAIN));

    mprf("Your %s unmeld%s from your body.",
            comma_separated_line(unmeld_msg.begin(), unmeld_msg.end()).c_str(),
            unmeld_msg.size() > 1 ? "" : "s");

    // Now, simultaneously do equip effects for all unmelded items.
    for (item_def* unmeld_item : to_unmeld)
        equip_effect(unmeld_item->link, true, true);
}

/**
 * Finds all items the player has equipped which could fit into a given slot
 * (even if they may not strictly be in that slot - but a flexible slot instead.)
 *
 * @param slot   The slot to scan for. This may be a 'synthetic' slot like
 *               SLOT_ALL_JEWELLERY (which contains both SLOT_RING and SLOT_AMULET).
 * @param include_melded  Whether to also include equipped items which are
 *                        currently melded (defaults to false).
 * @param attuned_only    Whether to only return items which are attuned (ie:
 *                        regen-granting items which have been worn at full HP)
 *
 * @return A vector containing all non-overflow items equipped in a slot
 *         compatible with the specified slot.
 */
vector<item_def*> player_equip_set::get_slot_items(equipment_slot slot,
                                                   bool include_melded,
                                                   bool attuned_only) const
{
    vector<item_def*> found;
    const vector<equipment_slot>& slots = get_alternate_slots(slot);

    // Calculate how many of a given item we could possibly find, so we can
    // abort early.
    int max = 0;
    for (equipment_slot _slot : slots)
        max += num_slots[_slot];

    if (max == 0)
        return found;

    for (player_equip_entry entry : items)
    {
        for (equipment_slot _slot : slots)
        {
            if (entry.slot == _slot && !entry.is_overflow
                && (include_melded || !entry.melded)
                && (!attuned_only || entry.attuned))
            {
                item_def* item = &entry.get_item();

                // While these slots are flexible in what they can contain (for
                // Coglins), if we asked for weapons, we should only get weapons
                // back. Same for shields/orbs.
                if (slot == SLOT_WEAPON && !is_weapon(*item)
                    || slot == SLOT_OFFHAND && item->base_type != OBJ_ARMOUR)
                {
                    continue;
                }

                found.push_back(item);

                // Abort early if we found as many as possible.
                if ((int)found.size() == max)
                    return found;
            }
        }
    }

    return found;
}

// Note: does *not* check 'alternative' slots and *does* return overflow entries,
// unlike get_slot_items(), since this used for chain removal checks.
vector<player_equip_entry> player_equip_set::get_slot_entries(equipment_slot slot) const
{
    vector<player_equip_entry> found;
    for (player_equip_entry entry : items)
    {
        if (entry.slot == slot)
            found.push_back(entry);
    }

    return found;
}

// Similar to get_slot_items(), but directly returns the first item found.
// (Used as a shorthand for things like actor::body_armour(), where the behavior
// of more than one item is unsupported anyway.)
item_def* player_equip_set::get_first_slot_item(equipment_slot slot, bool include_melded) const
{
    const vector<equipment_slot>& slots = get_alternate_slots(slot);
    for (const player_equip_entry& entry : items)
    {
        for (equipment_slot _slot : slots)
            if (entry.slot == _slot && !entry.is_overflow
                && (include_melded || !entry.melded))
            {
                item_def* item = &entry.get_item();

                // While these slots are flexible in what they can contain (for
                // Coglins), if we asked for weapons, we should only get weapons
                // back. Same for shields/orbs.
                if (slot == SLOT_WEAPON && !is_weapon(*item)
                    || slot == SLOT_OFFHAND && item->base_type != OBJ_ARMOUR)
                {
                    continue;
                }

                return item;
            }
    }

    return nullptr;
}

player_equip_entry& player_equip_set::get_entry_for(const item_def& item)
{
    ASSERT(in_inventory(item));

    for (player_equip_entry& entry : items)
    {
        if (entry.is_overflow)
            continue;

        if (entry.item == item.link)
            return entry;
    }

    die("Attempting to access equip entry for unequipped item %s",
            item.name(DESC_PLAIN).c_str());
}

/**
 * Checks whether the slot that mutations apply to is covered.
 * (This is largely used to check if claws are covered by gloves, talons
 * covered by boots, etc.)
 */
bool player_equip_set::innate_slot_is_covered(equipment_slot slot) const
{
    int innate_slots = slot_count(slot, nullptr, false, false, false);
    if (innate_slots == 0 || slot_is_melded(slot))
        return false;

    // Check whether we have an unmelded slot free.
    int filled = 0;
    for (const player_equip_entry& entry : items)
        if (entry.slot == slot && !entry.melded)
            ++filled;

    return filled >= unmelded_slot_count(slot);
}

/**
 * Changes the second slot of any equipped two-hander to a specified slot type.
 * (Used to handle two-handers when entering/leaving Fortress Crab form.)
 *
 * Note: Does not verify that the player has a slot of the specified type. The
 *       caller is responsible for only do so when appropriate.
 */
void player_equip_set::shift_twohander_to_slot(equipment_slot new_slot)
{
    item_def* wpn = get_first_slot_item(SLOT_WEAPON);
    if (!wpn || you.hands_reqd(*wpn) != HANDS_TWO)
        return;

    // If being told to move to offhand, respect Coglin's special offhand slot.
    if (new_slot == SLOT_OFFHAND
        && num_slots[SLOT_OFFHAND] == 0 && num_slots[SLOT_WEAPON_OR_OFFHAND] > 0)
    {
        new_slot = SLOT_WEAPON_OR_OFFHAND;
    }

    for (player_equip_entry& entry : items)
    {
        if (entry.item != wpn->link)
            continue;

        if (entry.slot != SLOT_WEAPON)
            entry.slot = new_slot;
    }
}

// Silently swap the weapon from the coglin-offhand slot to the weapon slot,
// with no equip/unequip effects. This will move a main weapon to offhand if
// there is one present, and do nothing if there is no offhand weapon.
void player_equip_set::swap_offhand_weapon_to_main()
{
    player_equip_entry* weapon = nullptr;
    player_equip_entry* offhand = nullptr;
    for (player_equip_entry& entry : items)
    {
        if (entry.is_overflow || !is_weapon(entry.get_item()))
            continue;

        if (entry.slot == SLOT_WEAPON_OR_OFFHAND)
            offhand = &entry;

        if (entry.slot == SLOT_WEAPON)
            weapon = &entry;
    }

    if (offhand)
    {
        offhand->slot = SLOT_WEAPON;
        if (weapon)
            weapon->slot = SLOT_WEAPON_OR_OFFHAND;
    }
}

/*
* Does this entry fit in the other headgear slot, optionally ignoring another
* entry?
*/
bool player_equip_set::headgear_fits_in_other_slot(
    const player_equip_entry &entry, const player_equip_entry *to_ignore) const
{
    equipment_slot target_slot = entry.slot == SLOT_HELMET ? SLOT_EXTERNAL_HELMET : SLOT_HELMET;
    if (target_slot == SLOT_HELMET && unfitting_hard_helmet(entry.get_item(), false))
        return false;
    int unmelded_capacity = unmelded_slot_count(target_slot);
    int total_capacity = slot_count(target_slot, nullptr, true);
    int melded = 0;
    int unmelded = 0;
    for (const player_equip_entry& other_entry : items)
    {
        if (&other_entry == to_ignore)
            continue;
        if (other_entry.slot == target_slot)
        {
            if (other_entry.melded)
                melded++;
            else
                unmelded++;
        }
    }
    // Must have total capacity for all items, and for unmelded items must also
    // have unmelded capacity.
    if (total_capacity <= melded + unmelded)
        return false;
    if (!entry.melded && unmelded_capacity <= unmelded)
        return false;
    return true;
}

/**
 * Attempts to find a new slot for any hat that won't fit in its current one.
 */
void player_equip_set::maybe_reseat_headgear()
{
    player_equip_entry *bad_helmet = nullptr;
    for (const equipment_slot slot : {SLOT_HELMET, SLOT_EXTERNAL_HELMET})
    {
        size_t unmelded_capacity = unmelded_slot_count(slot);
        size_t total_capacity = slot_count(slot, nullptr, true);
        vector<player_equip_entry*> unmelded;
        vector<player_equip_entry*> melded;

        for (player_equip_entry& entry : items)
        {
            if (entry.slot == slot)
            {
                (entry.melded ? melded : unmelded).push_back(&entry);
                if (slot == SLOT_HELMET && unfitting_hard_helmet(entry.get_item(), false))
                    bad_helmet = &entry;
            }
        }

        // Look for an item that overflows the slots
        if (!bad_helmet)
        {
            if (unmelded.size() > unmelded_capacity)
                bad_helmet = unmelded[unmelded_capacity];
            else if (melded.size() + unmelded.size() > total_capacity)
            {
                int index = total_capacity - unmelded.size();
                bad_helmet = melded[index];
            }
        }
    }

    if (!bad_helmet)
        return;

    equipment_slot target_slot = bad_helmet->slot == SLOT_HELMET
        ? SLOT_EXTERNAL_HELMET
        : SLOT_HELMET;
    // Try just moving it across.
    if (headgear_fits_in_other_slot(*bad_helmet))
        bad_helmet->slot = target_slot;
    else
    {
        // Try swapping with an item. This may be of a different meldedness, as
        // a melded item may be occupying an unmelded slot.
        for (player_equip_entry& candidate : items)
        {
            if (candidate.slot != target_slot)
                continue;
            // Check each can move to the other's slot.
            if (headgear_fits_in_other_slot(*bad_helmet, &candidate)
                && headgear_fits_in_other_slot(candidate, bad_helmet))
            {
                candidate.slot = bad_helmet->slot;
                bad_helmet->slot = target_slot;
                return;
            }
        }
    }
}

/**
 * Recalculate the player's max hp and set the current hp based on the %change
 * of max hp. This has resulted from our having equipped an artefact that
 * changes max hp.
 */
static void _calc_hp_artefact()
{
    calc_hp();
    if (you.hp_max <= 0) // Borgnjor's abusers...
        player_die(KILLED_BY_DRAINING);
}

static void _flight_equip()
{
    if (you.airborne()) // already aloft
        mpr("You feel rather light.");
    else
        float_player();
    you.attribute[ATTR_PERM_FLIGHT] = 1;
}

// Attempts to immediately put an item in the first compatable slot, without
// prompts, messages, or equip effects. (Used by new game equipment setup and
// equipment effect previews.)
void autoequip_item(item_def& item)
{
    ASSERT(in_inventory(item));

    bool dummy;
    equipment_slot slot = you.equipment.find_slot_to_equip_item(item, dummy);
    if (slot != SLOT_UNUSED)
        equip_item(slot, item.link, false, true);
}

// Equip a given item in a given slot, update our equipment info, and possible
// run on-wield effects.
void equip_item(equipment_slot slot, int item_slot, bool msg, bool skip_effects)
{
    ASSERT_RANGE(slot, SLOT_WEAPON, NUM_EQUIP_SLOTS);
    ASSERT_RANGE(item_slot, 0, MAX_GEAR);

    item_def& item = you.inv[item_slot];

    const unsigned int old_talents = your_talents().size();

#ifdef USE_SOUND
    if (is_weapon(item))
        parse_sound(WIELD_WEAPON_SOUND);
    else if (item.base_type == OBJ_ARMOUR)
        parse_sound(EQUIP_ARMOUR_SOUND);
    else if (item.base_type == OBJ_JEWELLERY)
        parse_sound(WEAR_JEWELLERY_SOUND);
#endif

    you.equipment.add(item, slot);
    you.equipment.update();

    if (!skip_effects)
        equip_effect(item_slot, false, msg);

    you.gear_change = true;

    if (is_weapon(item))
    {
        you.wield_change  = true;
        you.received_weapon_warning = false;
        quiver::on_weapon_changed();
    }

#ifdef USE_TILE_LOCAL
    if (your_talents().size() != old_talents)
    {
        tiles.layout_statcol();
        redraw_screen();
        update_screen();
    }
#endif

    check_item_hint(item, old_talents);
}

// Unequip an equipped item (possibly melded).
bool unequip_item(item_def& item, bool msg, bool skip_effects,
                  bool maybe_destroy)
{
#ifdef USE_TILE_LOCAL
    const unsigned int old_talents = your_talents().size();
#endif

#ifdef USE_SOUND
    parse_sound(item.base_type == OBJ_JEWELLERY
                                        ? REMOVE_JEWELLERY_SOUND :
                    is_weapon(item) ? WIELD_NOTHING_SOUND
                                    : DEQUIP_ARMOUR_SOUND);
#endif

    if (is_weapon(item) && you.has_mutation(MUT_SLOW_WIELD) && !skip_effects)
        say_farewell_to_weapon(item);

    const int item_slot = item.link;
    bool was_melded = item_is_melded(item);
    you.equipment.remove(item);
    // Move hats off a removed skull. This doesn't just need calling for the
    // skull itself, because if we remove a skull and a hat, the move is only
    // possible after both are gone.
    you.equipment.maybe_reseat_headgear();
    you.equipment.update();

    if (!skip_effects)
        unequip_effect(item_slot, false, msg, was_melded, maybe_destroy);

    ash_check_bondage();
    you.last_unequip = item_slot;

#ifdef USE_TILE_LOCAL
    if (your_talents().size() != old_talents)
    {
        tiles.layout_statcol();
        redraw_screen();
        update_screen();
    }
#endif

    you.gear_change = true;

    if (is_weapon(item))
    {
        you.wield_change  = true;
        quiver::on_weapon_changed();
    }

    return true;
}

static void _equip_weapon_effect(item_def& item, bool showMsgs, bool unmeld);
static void _unequip_weapon_effect(item_def& item, bool showMsgs, bool meld,
                                   bool was_melded);
static void _equip_armour_effect(item_def& arm, bool unmeld);
static void _unequip_armour_effect(item_def& item, bool meld, bool was_melded);
static void _equip_jewellery_effect(item_def &item, bool unmeld);
static void _unequip_jewellery_effect(item_def &item, bool meld, bool was_melded);
static void _handle_regen_item_equip(const item_def& item);

void equip_effect(int item_slot, bool unmeld, bool msg)
{
    item_def& item = you.inv[item_slot];

    const interrupt_block block_unmeld_interrupts(unmeld);

    identify_item(item);

    if (is_artefact(item))
        equip_artefact_effect(item, &msg, unmeld);

    if (is_weapon(item))
        _equip_weapon_effect(item, msg, unmeld);
    else if (item.base_type == OBJ_ARMOUR)
        _equip_armour_effect(item, unmeld);
    else if (item.base_type == OBJ_JEWELLERY)
        _equip_jewellery_effect(item, unmeld);

    if (item_affects_agrid(item))
        invalidate_agrid();

    if (!unmeld)
        _handle_regen_item_equip(item);

    if (!unmeld && item_gives_equip_slots(item))
        ash_check_bondage();
}

static void _unequip_maybe_destroy_item(item_def& item, bool quiet)
{
    // Cursed and fragile items should always be destroyed on unequip.
    if ((is_artefact(item) && artefact_property(item, ARTP_FRAGILE))
        || item.cursed() || item.summoned())
    {
        if (item.summoned() && !quiet)
            mprf("%s crumbles into nothing.", item.name(DESC_YOUR).c_str());

        dec_inv_item_quantity(item.link, 1);
    }
}

void unequip_effect(int item_slot, bool meld, bool msg, bool was_melded,
                    bool maybe_destroy)
{
    item_def& item = you.inv[item_slot];

    const interrupt_block block_meld_interrupts(meld);

    if (is_artefact(item))
        unequip_artefact_effect(item, &msg, meld, was_melded);

    if (is_weapon(item))
        _unequip_weapon_effect(item, msg, meld, was_melded);
    else if (item.base_type == OBJ_ARMOUR)
        _unequip_armour_effect(item, meld, was_melded);
    else if (item.base_type == OBJ_JEWELLERY)
        _unequip_jewellery_effect(item, meld, was_melded);

    if (item_affects_agrid(item))
        invalidate_agrid();

    if (!meld && maybe_destroy)
        _unequip_maybe_destroy_item(item, !msg);
}

///////////////////////////////////////////////////////////
// Actual equip and unequip effect implementation below
//

void equip_artefact_effect(item_def &item, bool *show_msgs, bool unmeld)
{
    ASSERT(is_artefact(item));

    // Call unrandart equip function first, so that it can modify the
    // artefact's properties before they're applied.
    if (is_unrandom_artefact(item))
    {
        const unrandart_entry *entry = get_unrand_entry(item.unrand_idx);

        if (entry->equip_func)
            entry->equip_func(&item, show_msgs, unmeld);
    }

    const bool msg          = !show_msgs || *show_msgs;

    artefact_properties_t  proprt;
    artefact_properties(item, proprt);

    if (proprt[ARTP_AC] || proprt[ARTP_SHIELDING])
        you.redraw_armour_class = true;

    if (proprt[ARTP_EVASION])
        you.redraw_evasion = true;

    if (proprt[ARTP_SEE_INVISIBLE])
        env.invis_knowledge.clear();

    // Modify ability scores.
    notify_stat_change(STAT_STR, proprt[ARTP_STRENGTH],
                       !(msg && proprt[ARTP_STRENGTH]));
    notify_stat_change(STAT_INT, proprt[ARTP_INTELLIGENCE],
                       !(msg && proprt[ARTP_INTELLIGENCE]));
    notify_stat_change(STAT_DEX, proprt[ARTP_DEXTERITY],
                       !(msg && proprt[ARTP_DEXTERITY]));

    if (proprt[ARTP_FLY])
        _flight_equip();

    if (proprt[ARTP_CONTAM] && msg && !unmeld)
        mpr("You feel a build-up of mutagenic energy.");

    if (proprt[ARTP_BANE] && !unmeld)
    {
        if (msg)
            mpr("You feel a malign power afflict you.");
        add_bane(NUM_BANES, "Equipping an artefact");
    }

    if (proprt[ARTP_RAMPAGING] && msg && !you.has_mutation(MUT_STAMPEDE))
        mpr("You feel ready to rampage towards enemies.");

    if (proprt[ARTP_ARCHMAGI] && msg)
    {
        if (!you.skill(SK_SPELLCASTING))
            mpr("You feel strangely lacking in power.");
        else
            mpr("You feel powerful.");
    }

    if (proprt[ARTP_HP])
        _calc_hp_artefact();

    // Let's try this here instead of up there.
    if (proprt[ARTP_MAGICAL_POWER])
        calc_mp();
}

void unequip_artefact_effect(item_def &item,  bool *show_msgs, bool meld,
                             bool was_melded)
{
    ASSERT(is_artefact(item));

    artefact_properties_t proprt;
    artefact_properties(item, proprt);
    const bool msg = !show_msgs || *show_msgs;

    // Almost all effects should trigger exactly once if this function is
    // called twice to meld and then destroy an object - that is, either on
    // !was_melded or on !meld and not on both.
    if (!was_melded)
    {
        // This doesn't trigger for melding because we must finish the
        // transformation before landing the player (in case we are going into
        // a flying form).
        if (proprt[ARTP_FLY] != 0 && !meld)
            land_player();

        if (proprt[ARTP_AC] || proprt[ARTP_SHIELDING])
            you.redraw_armour_class = true;

        if (proprt[ARTP_EVASION])
            you.redraw_evasion = true;

        if (proprt[ARTP_HP])
            _calc_hp_artefact();

        if (proprt[ARTP_MAGICAL_POWER] && !you.has_mutation(MUT_HP_CASTING))
        {
            const bool gives_mp = proprt[ARTP_MAGICAL_POWER] > 0;
            if (msg)
                canned_msg(gives_mp ? MSG_MANA_DECREASE : MSG_MANA_INCREASE);
            if (gives_mp)
                pay_mp(proprt[ARTP_MAGICAL_POWER]);
            calc_mp();
        }

        notify_stat_change(STAT_STR, -proprt[ARTP_STRENGTH],
                           !(msg && proprt[ARTP_STRENGTH]));
        notify_stat_change(STAT_INT, -proprt[ARTP_INTELLIGENCE],
                           !(msg && proprt[ARTP_INTELLIGENCE]));
        notify_stat_change(STAT_DEX, -proprt[ARTP_DEXTERITY],
                           !(msg && proprt[ARTP_DEXTERITY]));

        if (proprt[ARTP_RAMPAGING] && msg && !you.rampaging())
            mpr("You no longer feel able to rampage towards enemies.");

        if (proprt[ARTP_ARCHMAGI] && msg)
            mpr("You feel strangely numb.");

        if (proprt[ARTP_SEE_INVISIBLE])
            mark_unseen_monsters();

        if (is_unrandom_artefact(item))
        {
            const unrandart_entry *entry = get_unrand_entry(item.unrand_idx);

            if (entry->unequip_func)
                entry->unequip_func(&item, show_msgs);
        }
    }

    // On-removal effects get skipped when melding.
    if (!meld)
    {
        if (proprt[ARTP_CONTAM])
        {
            mpr("Mutagenic energies flood into your body!");
            contaminate_player(1200, true);
        }

        if (proprt[ARTP_DRAIN])
            drain_player(150, true, true);

        if (artefact_property(item, ARTP_FRAGILE))
        {
            mprf("%s crumbles to dust!", item.name(DESC_THE).c_str());

            // Hide unwield messages for weapons that have already been destroyed.
            if (item.base_type == OBJ_WEAPONS)
                *show_msgs = false;
        }
    }
}

// Provide a function for handling initial wielding of 'special' weapons
static void _equip_weapon_effect(item_def& item, bool showMsgs, bool unmeld)
{
    you.wield_change = true;
    quiver::on_weapon_changed();

    // message first
    int special = get_weapon_brand(item);
    if (showMsgs && item.base_type != OBJ_STAVES)
    {
        // Making the assumption that this is the only way to wield one of these.
        if (!unmeld && item.sub_type == WPN_CENTIPEDE)
        {
            mprf("You grip the centipede bauble in your %s and it winds around "
                 "your %s and fuses with it.",
                 you.hand_name(false).c_str(), you.arm_name(false).c_str());
        }

        const string item_name = item.name(DESC_YOUR);
        switch (special)
        {
        case SPWPN_FLAMING:
            mprf("%s bursts into flame!", item_name.c_str());
            break;

        case SPWPN_FREEZING:
            mprf("%s %s", item_name.c_str(),
                is_range_weapon(item) ?
                    "is covered in frost." :
                    "glows with a cold blue light!");
            break;

        case SPWPN_HOLY_WRATH:
            if (you.undead_or_demonic())
            {
                mprf("%s sits dull and lifeless in your grasp.",
                        item_name.c_str());
            }
            else
            {
                mprf("%s softly glows with a divine radiance!",
                        item_name.c_str());
            }
            break;

        case SPWPN_FOUL_FLAME:
            if (you.is_holy())
            {
                mprf("%s sits dull and lifeless in your grasp.",
                        item_name.c_str());
            }
            else
            {
                mprf("%s glows horrifically with a foul blackness!",
                        item_name.c_str());
            }
            break;

        case SPWPN_ELECTROCUTION:
            if (!silenced(you.pos()))
            {
                mprf(MSGCH_SOUND,
                        "You hear the crackle of electricity.");
            }
            else
                mpr("You see sparks fly.");
            break;

        case SPWPN_VENOM:
            mprf("%s begins to drip with poison!", item_name.c_str());
            break;

        case SPWPN_PROTECTION:
            mprf("%s hums with potential!", item_name.c_str());
            break;

        case SPWPN_DRAINING:
            mpr("You sense an unholy aura.");
            break;

        case SPWPN_SPEED:
            mpr(you.hands_act("tingle", "!"));
            break;

        case SPWPN_VAMPIRISM:
            mpr("You feel a sense of dread.");
            break;

        case SPWPN_PAIN:
        {
            const string your_arm = you.arm_name(false);
            if (you_worship(GOD_TROG))
            {
                mprf(MSGCH_GOD, "Trog suppresses %s necromantic effect.",
                        apostrophise(item_name).c_str());
            }
            else if (you.skill(SK_NECROMANCY) == 0)
                mpr("You have a feeling of ineptitude.");
            else if (you.skill(SK_NECROMANCY) <= 6)
            {
                mprf("Pain shudders through your %s!",
                        your_arm.c_str());
            }
            else
            {
                mprf("A searing pain shoots up your %s!",
                        your_arm.c_str());
            }
            break;
        }

        case SPWPN_CHAOS:
            mprf("%s is briefly surrounded by a scintillating aura of "
                    "random colours.", item_name.c_str());
            break;

        case SPWPN_PENETRATION:
        {
            // FIXME: make hands_act take a pre-verb adverb so we can
            // use it here.
            bool plural = true;
            string hand = you.hand_name(true, &plural);

            mprf("Your %s briefly %s through it before you manage "
                    "to get a firm grip on it.",
                    hand.c_str(), conjugate_verb("pass", plural).c_str());
            break;
        }

        case SPWPN_REAPING:
            mprf("%s is briefly surrounded by shifting shadows.",
                    item_name.c_str());
            break;

        case SPWPN_ANTIMAGIC:
            if (you.has_mutation(MUT_HP_CASTING))
                mpr("You feel a force failing to suppress your magic.");
            else
            {
                // Even if your maxmp is 0.
                mpr("You feel magic leave you.");
            }
            break;

        case SPWPN_DISTORTION:
            mpr("Space warps around you for a moment!");
            break;

        case SPWPN_ACID:
            mprf("%s begins to ooze corrosive slime!", item_name.c_str());
            break;

        case SPWPN_SPECTRAL:
            mprf("You feel a bond with %s.", item_name.c_str());
            break;

        case SPWPN_REBUKE:
            mprf("%s quivers in your %s.", item_name.c_str(), you.hand_name(true).c_str());
            break;

        case SPWPN_VALOUR:
            if (you.hp > you.hp_max * 4 / 5)
                mprf("Your weapon gleams with eagerness.");
            else
                mprf("%s feels dull in your %s.", item_name.c_str(), you.hand_name(true).c_str());
            break;

        case SPWPN_ENTANGLING:
            mprf("Vines begin sprouting from %s.", item_name.c_str());
            break;

        case SPWPN_SUNDERING:
            mprf("%s gleams with a vicious edge.", item_name.c_str());
            break;

        case SPWPN_CONCUSSION:
            mprf("%s radiates an overwhelming force.", item_name.c_str());
            break;

        case SPWPN_DEVIOUS:
            mpr("You feel a baleful cunning.");
            break;

        default:
            break;
        }
    }

    if (item.sub_type == WPN_ATHAME)
    {
        if (you.hp <= 2)
        {
            mprf("Your athame gleams mockingly in your nearly-%s state.",
                 (you.is_nonliving() || you.is_lifeless_undead()) ? "destroyed" :
                                                                    "dead");
        }
        else
        {
            mprf("Your athame demands its blood price!%s",
                 you.has_blood() ? "" : " (Figuratively speaking.)");
            ouch(max(you.hp / 10, 1), KILLED_BY_SELF_AIMED, MID_PLAYER,
                 nullptr, nullptr, true);
        }
    }

    if (special == SPWPN_ANTIMAGIC)
        calc_mp();

    if (!unmeld)
        mprf_nocap("%s", item.name(DESC_INVENTORY_EQUIP).c_str());
}

static void _unequip_weapon_effect(item_def& item, bool showMsgs, bool meld,
                                   bool was_melded)
{
    if (was_melded)
    {
        if (item.base_type == OBJ_WEAPONS
            && get_weapon_brand(item) == SPWPN_DISTORTION)
        {
            unwield_distortion();
        }
        return;
    }

    you.wield_change = true;
    quiver::on_weapon_changed();

    if (item.base_type == OBJ_WEAPONS)
    {
        const int brand = get_weapon_brand(item);

        if (brand != SPWPN_NORMAL)
        {
            const string msg = item.name(DESC_YOUR);

            switch (brand)
            {
            case SPWPN_FLAMING:
                if (showMsgs)
                    mprf("%s stops flaming.", msg.c_str());
                break;

            case SPWPN_HOLY_WRATH:
                if (showMsgs && !you.undead_or_demonic())
                    mprf("%s stops glowing.", msg.c_str());
                break;

            case SPWPN_FOUL_FLAME:
                if (showMsgs && !you.is_holy())
                    mprf("%s stops glowing.", msg.c_str());
                break;

            case SPWPN_FREEZING:
                if (showMsgs)
                    mprf("%s stops glowing.", msg.c_str());
                break;

            case SPWPN_ELECTROCUTION:
                if (showMsgs)
                    mprf("%s stops crackling.", msg.c_str());
                break;

            case SPWPN_VENOM:
                if (showMsgs)
                    mprf("%s stops dripping with poison.", msg.c_str());
                break;

            case SPWPN_PROTECTION:
                if (showMsgs)
                    mprf("%s goes still.", msg.c_str());
                if (you.duration[DUR_SPWPN_PROTECTION])
                {
                    you.duration[DUR_SPWPN_PROTECTION] = 0;
                    you.redraw_armour_class = true;
                }
                break;

            case SPWPN_VAMPIRISM:
                if (showMsgs)
                    mpr("You feel the dreadful sensation subside.");
                break;

            case SPWPN_DISTORTION:
                if (!meld)
                    unwield_distortion();

                break;

            case SPWPN_ANTIMAGIC:
                calc_mp();
                if (!you.has_mutation(MUT_HP_CASTING))
                    mpr("You feel magic returning to you.");
                break;

            case SPWPN_SPECTRAL:
                {
                    monster *spectral_weapon = find_spectral_weapon(item);
                    if (spectral_weapon)
                        end_spectral_weapon(spectral_weapon, false, false);
                }
                break;

                // NOTE: When more are added here, *must* duplicate unwielding
                // effect when reading brand weapon in read() in item-use.cc

            case SPWPN_ACID:
                mprf("%s stops oozing corrosive slime.", msg.c_str());
                break;

            case SPWPN_REBUKE:
                if (showMsgs)
                    mprf("%s stops quivering.", msg.c_str());
                break;

            case SPWPN_VALOUR:
                mpr("You feel very meek.");
                you.weaken(&you, 10);
                break;

            case SPWPN_ENTANGLING:
                mprf("The vines retreat back into %s.", msg.c_str());
                you.stop_directly_constricting_all(true);
                break;

            case SPWPN_SUNDERING:
                mprf("%s goes dull.", msg.c_str());
                break;

            case SPWPN_CONCUSSION:
                if (showMsgs)
                    mprf("%s stops radiating force.", msg.c_str());
                break;

            case SPWPN_DEVIOUS:
                mpr("You feel guileless.");
                you.duration[DUR_DEVIOUS] = 0;
                you.redraw_evasion = true;
                break;
            }
        }
    }
}

static void _spirit_shield_message(bool unmeld)
{
    if (!unmeld && you.spirit_shield() < 2 && !you.has_mutation(MUT_HP_CASTING))
    {
        mpr("You feel your power drawn to a protective spirit.");
#if TAG_MAJOR_VERSION == 34
        if (you.species == SP_DEEP_DWARF)
        {
            drain_mp(you.magic_points, true);
            mpr("Now linked to your health, your magic stops regenerating.");
        }
#endif
    }
    else if (!unmeld && (you.get_mutation_level(MUT_MANA_SHIELD)
                         || you.has_mutation(MUT_HP_CASTING)))
    {
        mpr("You feel the presence of a powerless spirit.");
    }
    else if (!you.get_mutation_level(MUT_MANA_SHIELD))
        mpr("You feel spirits watching over you.");
}

static void _zonguldrok_comment_on_hat(const item_def& hat)
{
    // Make sure this is the hat actually *on* Zonguldrok (which for now we
    // consider to be 'your last one'. It's possible in the future, this may
    // become untrue.)
    vector<item_def*> hats = you.equipment.get_slot_items(SLOT_EXTERNAL_HELMET);
    if (hats.empty()
        || (int)hats.size() != you.equipment.unmelded_slot_count(SLOT_EXTERNAL_HELMET)
        || &hat != hats.back())
    {
        return;
    }

    string key;
    if (is_artefact(hat))
        key = "zonguldrok hat good";
    else if (hat.brand)
        key = "zonguldrok hat okay";
    else
        key = "zonguldrok hat bad";

    if (is_unrandom_artefact(hat))
    {
        const unrandart_entry *entry = get_unrand_entry(hat.unrand_idx);
        string unrand_key = "zonguldrok hat " + string(entry->name);

        if (!getSpeakString(unrand_key).empty())
            key = unrand_key;
    }

    const string msg = "A voice whispers, \"" + getSpeakString(key) + "\"";
        mprf(MSGCH_TALK, "%s", msg.c_str());
}

static void _equip_armour_effect(item_def& arm, bool unmeld)
{
    int ego = get_armour_ego_type(arm);
    if (ego != SPARM_NORMAL)
    {
        switch (ego)
        {
        case SPARM_FIRE_RESISTANCE:
            mpr("You feel resistant to fire.");
            break;

        case SPARM_COLD_RESISTANCE:
            mpr("You feel resistant to cold.");
            break;

        case SPARM_POISON_RESISTANCE:
            if (player_res_poison(false, false, false) < 3)
                mpr("You feel resistant to poison.");
            break;

        case SPARM_SEE_INVISIBLE:
            mpr("You feel perceptive.");
            env.invis_knowledge.clear();
            break;

        case SPARM_INVISIBILITY:
            if (!you.duration[DUR_INVIS])
                mpr("You become transparent for a moment.");
            break;

        case SPARM_STRENGTH:
            notify_stat_change(STAT_STR, 3, false);
            break;

        case SPARM_DEXTERITY:
            notify_stat_change(STAT_DEX, 3, false);
            break;

        case SPARM_INTELLIGENCE:
            notify_stat_change(STAT_INT, 3, false);
            break;

        case SPARM_PONDEROUSNESS:
            mpr("You feel rather ponderous.");
            break;

        case SPARM_FLYING:
            _flight_equip();
            break;

        case SPARM_WILLPOWER:
            mpr("You feel strong-willed.");
            break;

        case SPARM_PROTECTION:
            mpr("You feel protected.");
            break;

        case SPARM_STEALTH:
            if (!you.get_mutation_level(MUT_NO_STEALTH))
                mpr("You feel stealthy.");
            break;

        case SPARM_RESISTANCE:
            mpr("You feel resistant to extremes of temperature.");
            break;

        case SPARM_POSITIVE_ENERGY:
            mpr("You feel more protected from negative energy.");
            break;

        case SPARM_ARCHMAGI:
            if (!you.skill(SK_SPELLCASTING))
                mpr("You feel strangely lacking in power.");
            else
                mpr("You feel powerful.");
            break;

        case SPARM_SPIRIT_SHIELD:
            _spirit_shield_message(unmeld);
            break;

        case SPARM_HURLING:
            mpr("You feel that your aim is more steady.");
            break;

        case SPARM_REPULSION:
            mpr("You are surrounded by a repulsion field.");
            break;

        case SPARM_SHADOWS:
            mpr("It gets dark.");
            update_vision_range();
            break;

        case SPARM_RAMPAGING:
            if (!you.has_mutation(MUT_STAMPEDE))
                mpr("You feel ready to rampage towards enemies.");
            break;

        case SPARM_INFUSION:
            if (you.max_magic_points || you.has_mutation(MUT_HP_CASTING))
            {
                mprf("You feel magic pooling in your %s.",
                     you.hand_name(true).c_str());
            }
            else
            {
                bool can_plural = false;
                const string hands = you.hand_name(true, &can_plural);
                mprf("Your %s feel%s oddly empty.",
                     hands.c_str(), can_plural ? "" : "s");
            }
            break;

        }

    }

    you.redraw_armour_class = true;
    you.redraw_evasion = true;

    if ((arm.sub_type == ARM_HAT || arm.sub_type == ARM_HELMET)
        && !unmeld && you.unrand_equipped(UNRAND_SKULL_OF_ZONGULDROK))
    {
        _zonguldrok_comment_on_hat(arm);
    }
}

static void _unequip_armour_effect(item_def& item, bool meld, bool was_melded)
{
    // No armour brands have an effect when destroyed from melded.
    if (was_melded)
        return;
    you.redraw_armour_class = true;
    you.redraw_evasion = true;

    switch (get_armour_ego_type(item))
    {
    case SPARM_FIRE_RESISTANCE:
        mpr("You feel less resistant to fire.");
        break;

    case SPARM_COLD_RESISTANCE:
        mpr("You feel less resistant to cold.");
        break;

    case SPARM_POISON_RESISTANCE:
        if (player_res_poison() <= 0)
            mpr("You no longer feel resistant to poison.");
        break;

    case SPARM_SEE_INVISIBLE:
        if (!you.can_see_invisible())
        {
            mpr("You feel less perceptive.");
            mark_unseen_monsters();
        }
        break;

    case SPARM_STRENGTH:
        notify_stat_change(STAT_STR, -3, false);
        break;

    case SPARM_DEXTERITY:
        notify_stat_change(STAT_DEX, -3, false);
        break;

    case SPARM_INTELLIGENCE:
        notify_stat_change(STAT_INT, -3, false);
        break;

    case SPARM_PONDEROUSNESS:
    {
        // XX can the noun here be derived from the species walking verb?
        const string noun = you.species == SP_NAGA ? "slither" : "step";
        mprf("That put a bit of spring back into your %s.", noun.c_str());
        break;
    }

    case SPARM_FLYING:
        // XXX: Landing must be deferred until after form is actually changed.
        if (!meld)
            land_player();
        break;

    case SPARM_WILLPOWER:
        mpr("You feel less strong-willed.");
        break;

    case SPARM_PROTECTION:
        mpr("You feel less protected.");
        break;

    case SPARM_STEALTH:
        if (!you.get_mutation_level(MUT_NO_STEALTH))
            mpr("You feel less stealthy.");
        break;

    case SPARM_RESISTANCE:
        mpr("You feel hot and cold all over.");
        break;

    case SPARM_POSITIVE_ENERGY:
        mpr("You feel less protected from negative energy.");
        break;

    case SPARM_ARCHMAGI:
        mpr("You feel strangely numb.");
        break;

    case SPARM_SPIRIT_SHIELD:
        if (!you.spirit_shield())
        {
            mpr("You feel strangely alone.");
#if TAG_MAJOR_VERSION == 34
            if (you.species == SP_DEEP_DWARF)
                mpr("Your magic begins regenerating once more.");
#endif
        }
        break;

    case SPARM_HURLING:
        mpr("Your aim is not that steady anymore.");
        break;

    case SPARM_REPULSION:
        mpr("The haze of the repulsion field disappears.");
        break;

    case SPARM_SHADOWS:
        mpr("The dungeon's light returns to normal.");
        update_vision_range();
        break;

    case SPARM_RAMPAGING:
        if (!you.rampaging())
            mpr("You no longer feel able to rampage towards enemies.");
        break;

    case SPARM_INFUSION:
        if (you.max_magic_points || you.has_mutation(MUT_HP_CASTING))
            mprf("You feel magic leave your %s.", you.hand_name(true).c_str());
        break;

    default:
        break;
    }
}

static void _remove_amulet_of_faith(item_def &item)
{
#ifndef DEBUG_DIAGNOSTICS
    UNUSED(item);
#endif
    if (!faith_has_penalty())
        return;
    if (you_worship(GOD_RU))
    {
        // next sacrifice is going to be delaaaayed.
        ASSERT(you.raw_piety < piety_breakpoint(5));
#ifdef DEBUG_DIAGNOSTICS
        const int cur_delay = you.props[RU_SACRIFICE_DELAY_KEY].get_int();
#endif
        ru_reject_sacrifices(true);
        dprf("prev delay %d, new delay %d", cur_delay,
             you.props[RU_SACRIFICE_DELAY_KEY].get_int());
        return;
    }

    simple_god_message(" seems less interested in you.");

    const int piety_loss = div_rand_round(you.raw_piety, 3);
    // Piety penalty for removing the Amulet of Faith.
    mprf(MSGCH_GOD, "You feel less pious.");
    dprf("%s: piety drain: %d", item.name(DESC_PLAIN).c_str(), piety_loss);
    lose_piety(piety_loss);
}

static void _change_wildshape_status()
{
    calc_hp();
    calc_mp();
    redraw_screen();
    update_screen();
}

static void _handle_regen_item_equip(const item_def& item)
{
    const bool regen_hp = is_regen_item(item);
    const bool regen_mp = is_mana_regen_item(item);

    if (!regen_hp && !regen_mp)
        return;

    // The item is providing at least one of these two things, so let's check
    // attunement status.

    equipment_slot eq_slot = item_equip_slot(item);
    bool plural = (eq_slot == SLOT_BOOTS || eq_slot == SLOT_GLOVES);
    string item_name = is_artefact(item) ? get_artefact_name(item)
                                         : eq_slot == SLOT_AMULET
                                         ? "amulet"
                                         : lowercase_string(equip_slot_name(eq_slot, true));

#if TAG_MAJOR_VERSION == 34
    if (regen_hp && !regen_mp && you.get_mutation_level(MUT_NO_REGENERATION))
    {
        mprf("The %s feel%s cold and inert.", item_name.c_str(),
             plural ? "" : "s");
        return;
    }
#endif
    if (regen_mp && !regen_hp && !player_regenerates_mp()
        && !item.is_type(OBJ_JEWELLERY, AMU_CHEMISTRY))
    {
        mprf("The %s feel%s cold and inert.", item_name.c_str(),
             plural ? "" : "s");

        return;
    }

    bool low_mp = regen_mp && you.magic_points < you.max_magic_points;
    bool low_hp = regen_hp && you.hp < you.hp_max;

    if (!low_mp && !low_hp)
    {
        mprf("The %s throb%s to your%s body.", item_name.c_str(),
             plural ? " as they attune themselves" : "s as it attunes itself",
             regen_hp ? " uninjured" : "");
        you.equipment.get_entry_for(item).attuned = true;
        return;
    }

    mprf("The %s cannot attune %s to your%s body.", item_name.c_str(),
         plural ? "themselves" : "itself", low_hp ? " injured" : " exhausted");

    return;
}

bool acrobat_boost_active()
{
    return player_acrobatic()
           && you.duration[DUR_ACROBAT]
           && (!you.caught())
           && (!you.is_constricted());
}

bool parrying_boost_active()
{
    return player_parrying() && you.duration[DUR_PARRYING];
}

static void _equip_amulet_of_reflection()
{
    you.redraw_armour_class = true;
    mpr("You feel a shielding aura gather around you.");
}

static void _equip_jewellery_effect(item_def &item, bool unmeld)
{
    switch (item.sub_type)
    {
    case RING_SEE_INVISIBLE:
        env.invis_knowledge.clear();
        break;

    case RING_FLIGHT:
        _flight_equip();
        break;

    case RING_PROTECTION:
        you.redraw_armour_class = true;
        break;

    case RING_EVASION:
        you.redraw_evasion = true;
        break;

    case RING_STRENGTH:
        notify_stat_change(STAT_STR, item.plus, false);
        break;

    case RING_DEXTERITY:
        notify_stat_change(STAT_DEX, item.plus, false);
        break;

    case RING_INTELLIGENCE:
        notify_stat_change(STAT_INT, item.plus, false);
        break;

    case RING_MAGICAL_POWER:
        if (you.has_mutation(MUT_HP_CASTING))
        {
            mpr("You repel a surge of foreign magic.");
            break;
        }
        canned_msg(MSG_MANA_INCREASE);
        calc_mp();
        break;

    case AMU_FAITH:
    {
        if (you.has_mutation(MUT_FORLORN))
        {
            mpr("You feel a surge of self-confidence.");
            break;
        }
        if (you.has_mutation(MUT_FAITH))
        {
            mpr("You already have all the faith you need.");
            break;
        }

        const string ignore_reason = ignore_faith_reason();
        if (!ignore_reason.empty())
            simple_god_message(ignore_reason.c_str());
        else
        {
            mprf(MSGCH_GOD, "You feel a %ssurge of divine interest.",
                            you_worship(GOD_NO_GOD) ? "strange " : "");
        }
    }

        break;

    case AMU_ACROBAT:
        if (you.has_mutation(MUT_TENGU_FLIGHT))
            mpr("You feel no more acrobatic than usual.");
        else
            mpr("You feel ready to tumble and roll out of harm's way.");
        break;

    case AMU_REFLECTION:
        _equip_amulet_of_reflection();
        break;

    case AMU_WILDSHAPE:
        mpr("You feel a wild power.");
        _change_wildshape_status();
        break;

    case AMU_CHEMISTRY:
        mpr("You feel a deeper understanding of alchemy.");
        break;

    case AMU_DISSIPATION:
        mpr("You feel as though your troubles will go away faster.");
        break;

    case AMU_GUARDIAN_SPIRIT:
        _spirit_shield_message(unmeld);
        break;

    // Regeneration and Magic Regeneration amulets handled elsewhere.
    }

    if (!unmeld)
        mprf_nocap("%s", item.name(DESC_INVENTORY_EQUIP).c_str());
}

static void _unequip_jewellery_effect(item_def &item, bool meld, bool was_melded)
{
    // Only faith does anything when destroyed from melded.
    if (was_melded)
    {
        if (item.sub_type == AMU_FAITH)
            _remove_amulet_of_faith(item);
        return;
    }
    // The ring/amulet must already be removed from you.equipment at this point.
    switch (item.sub_type)
    {
    case RING_POSITIVE_ENERGY:
    case RING_POISON_RESISTANCE:
    case RING_PROTECTION_FROM_COLD:
    case RING_PROTECTION_FROM_FIRE:
    case RING_WILLPOWER:
    case RING_SLAYING:
    case RING_STEALTH:
    case RING_WIZARDRY:
        break;

    case RING_SEE_INVISIBLE:
        mark_unseen_monsters();
        break;

    case RING_PROTECTION:
        you.redraw_armour_class = true;
        break;

    case AMU_REFLECTION:
        you.redraw_armour_class = true;
        break;

    case RING_EVASION:
        you.redraw_evasion = true;
        break;

    case RING_STRENGTH:
        notify_stat_change(STAT_STR, -item.plus, false);
        break;

    case RING_DEXTERITY:
        notify_stat_change(STAT_DEX, -item.plus, false);
        break;

    case RING_INTELLIGENCE:
        notify_stat_change(STAT_INT, -item.plus, false);
        break;

    case RING_FLIGHT:
        // XXX: Landing must be deferred until after form is actually changed.
        if (!meld)
            land_player();
        break;

    case RING_MAGICAL_POWER:
        if (!you.has_mutation(MUT_HP_CASTING))
        {
            canned_msg(MSG_MANA_DECREASE);
            pay_mp(9);
        }
        break;

    case AMU_FAITH:
        if (!meld)
            _remove_amulet_of_faith(item);
        break;

    case AMU_WILDSHAPE:
        _change_wildshape_status();
        break;

#if TAG_MAJOR_VERSION == 34
    case AMU_GUARDIAN_SPIRIT:
        if (you.species == SP_DEEP_DWARF && player_regenerates_mp())
            mpr("Your magic begins regenerating once more.");
        break;
#endif

    }

    // Must occur after ring is removed. -- bwr
    calc_mp();
}

// This brand is supposed to be dangerous because it does large
// bonus damage, as well as banishment and other side effects,
// and you can rely on the occasional spatial bonus to mow down
// some opponents. It's far too powerful without a real risk.
// -- bwr [ed: ebering]
void unwield_distortion(bool brand)
{
    if (have_passive(passive_t::safe_distortion))
    {
        simple_god_message(make_stringf(" absorbs the residual spatial "
                           "distortion as you %s your "
                           "weapon.", brand ? "rebrand" : "unwield").c_str());
        return;
    }

    if (coinflip())
    {
        you.props[TELEPORTITIS_SOURCE].get_int() = MID_PLAYER;
        you_teleport_now("Space warps around you!");
    }
    else if (coinflip())
    {
        you.banish(nullptr,
                   make_stringf("%sing a weapon of distortion",
                                brand ? "rebrand" : "unwield").c_str(),
                   true);
    }
    else
    {
        mpr("Space warps into you!");
        contaminate_player(random2avg(3000, 3), true);
    }
}

// If this is a temporary item that stored which permanent item was swapped off
// to equip it, fetch that item if the player still has it in their inventory.
item_def* get_item_swap_back(const item_def& item)
{
    if (!item.props.exists(ITEM_SWAP_BACK_KEY))
        return nullptr;

    const mid_t id = item.props[ITEM_SWAP_BACK_KEY].get_int();

    for (int i = 0; i < MAX_GEAR; ++i)
    {
        if (you.inv[i].defined()
            && you.inv[i].props.exists(ITEM_UNIQUE_ID)
            && (mid_t)you.inv[i].props[ITEM_UNIQUE_ID].get_int() == id)
        {
            return &you.inv[i];
        }
    }

    return nullptr;
}
