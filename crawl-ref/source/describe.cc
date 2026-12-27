/**
 * @file
 * @brief Functions used to print information about various game objects.
**/

#include "AppHdr.h"

#include "describe.h"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>

#include "ability.h"
#include "abyss.h"
#include "adjust.h"
#include "areas.h"
#include "art-enum.h"
#include "artefact.h"
#include "branch.h"
#include "cloud.h" // cloud_type_name
#include "clua.h"
#include "colour.h"
#include "command.h"
#include "database.h"
#include "dbg-util.h"
#include "decks.h"
#include "delay.h"
#include "describe-spells.h"
#include "directn.h"
#include "english.h"
#include "env.h"
#include "evoke.h"
#include "tile-env.h"
#include "evoke.h"
#include "fight.h"
#include "ghost.h"
#include "god-abil.h"
#include "god-item.h"
#include "hints.h"
#include "invent.h"
#include "item-prop.h"
#include "item-status-flag-type.h"
#include "items.h"
#include "item-use.h"
#include "jobs.h"
#include "lang-fake.h"
#include "libutil.h"
#include "macro.h"
#include "melee-attack.h" // describe_to_hit
#include "message.h"
#include "mon-behv.h"
#include "mon-cast.h" // mons_spell_range
#include "mon-death.h"
#include "mon-explode.h" // mon_explode_dam/on_death
#include "mon-tentacle.h"
#include "movement.h"
#include "mutation.h" // mutation_name, get_mutation_desc
#include "output.h"
#include "potion.h"
#include "prompt.h"
#include "player.h"
#include "ranged-attack.h" // describe_to_hit
#include "religion.h"
#include "rltiles/tiledef-feat.h"
#include "shout.h"
#include "skills.h"
#include "species.h"
#include "spl-cast.h"
#include "spl-damage.h"
#include "spl-book.h"
#include "spl-goditem.h"
#include "spl-miscast.h"
#include "spl-summoning.h"
#include "spl-util.h"
#include "spl-zap.h"
#include "stash.h"
#include "state.h"
#include "stringutil.h" // to_string on Cygwin
#include "tag-version.h"
#include "terrain.h"
#include "throw.h"
#include "tile-flags.h"
#include "tilepick.h"
#ifdef USE_TILE_LOCAL
 #include "tilereg-crt.h"
 #include "rltiles/tiledef-dngn.h"
#endif
#ifdef USE_TILE
 #include "tileview.h"
#endif
#include "transform.h"
#include "travel.h"
#include "unicode.h"
#include "viewchar.h"
#include "viewmap.h"

using namespace ui;

static command_type _get_action(int key, vector<command_type> actions);
static void _print_bar(int value, int scale, const string &name,
                       ostringstream &result, int base_value = INT_MAX);

static void _describe_mons_to_hit(const monster_info& mi, ostringstream &result);
static string _describe_weapon_brand(const item_def &item);
static void _get_spell_description(spell_type spell,
                                   const monster_info *mon_owner,
                                   string &description);

struct property_descriptor;
static const property_descriptor & _get_artp_desc_data(artefact_prop_type p);

static string _describe_talisman(const item_def &item, bool verbose);
static string _describe_talisman_form(transformation form_type);

int show_description(const string &body, const tile_def *tile)
{
    describe_info inf;
    inf.body << body;
    return show_description(inf, tile);
}

int show_description(const describe_info &inf, const tile_def *tile,
                     const string &extra)
{
    auto vbox = make_shared<Box>(Widget::VERT);

    if (!inf.title.empty())
    {
        auto title_hbox = make_shared<Box>(Widget::HORZ);

#ifdef USE_TILE
        if (tile)
        {
            auto icon = make_shared<Image>();
            icon->set_tile(*tile);
            icon->set_margin_for_sdl(0, 10, 0, 0);
            title_hbox->add_child(std::move(icon));
        }
#else
        UNUSED(tile);
#endif

        auto title = make_shared<Text>(inf.title);
        title_hbox->add_child(std::move(title));

        title_hbox->set_cross_alignment(Widget::CENTER);
        title_hbox->set_margin_for_sdl(0, 0, 20, 0);
        title_hbox->set_margin_for_crt(0, 0, 1, 0);
        vbox->add_child(std::move(title_hbox));
    }

    auto desc_sw = make_shared<Switcher>();
    auto more_sw = make_shared<Switcher>();
    desc_sw->current() = 0;
    more_sw->current() = 0;

    const string descs[2] =  {
        trimmed_string(process_description(inf, false)),
        trimmed_string(inf.quote),
    };

    // TODO: maybe use CMD_MENU_CYCLE_MODE
    const char* mores[2] = {
        "[<w>!</w>]: <w>Description</w>|Quote",
        "[<w>!</w>]: Description|<w>Quote</w>",
    };

    shared_ptr<Text> desc_text;
    for (int i = 0; i < (inf.quote.empty() ? 1 : 2); i++)
    {
        const auto &desc = descs[static_cast<int>(i)];
        auto scroller = make_shared<Scroller>();
        auto fs = formatted_string::parse_string(trimmed_string(desc));
        auto text = make_shared<Text>(fs);
        text->set_wrap_text(true);
        if (i == 0)
            desc_text = text;
        scroller->set_child(text);
        desc_sw->add_child(std::move(scroller));
        more_sw->add_child(make_shared<Text>(
                formatted_string::parse_string(mores[i])));
    }

    more_sw->set_margin_for_sdl(20, 0, 0, 0);
    more_sw->set_margin_for_crt(1, 0, 0, 0);
    desc_sw->expand_h = false;
    desc_sw->align_x = Widget::STRETCH;
    vbox->add_child(desc_sw);
    if (!inf.quote.empty())
        vbox->add_child(more_sw);

#ifdef USE_TILE_LOCAL
    vbox->max_size().width = tiles.get_crt_font()->char_width()*80;
#endif

    auto popup = make_shared<ui::Popup>(vbox);

    bool done = false;
    bool show_extra = false;
    int lastch;
    // These both use ! to show more, so can't coexist.
    ASSERT(inf.quote.empty() || extra.empty());
    popup->on_keydown_event([&](const KeyEvent& ev) {
        lastch = ev.key();
        if (!inf.quote.empty() && (lastch == '!' || lastch == '^'))
            desc_sw->current() = more_sw->current() = 1 - desc_sw->current();
        else if (!extra.empty() && lastch == '!')
        {
            show_extra = !show_extra;
            desc_text->set_text(formatted_string::parse_string(
                show_extra ? extra : descs[0]));
#ifdef USE_TILE_WEB
            tiles.json_open_object();
            tiles.json_write_string("body",
                desc_text->get_text().to_colour_string(LIGHTGREY));
            tiles.ui_state_change("describe-spell-success", -1);
#endif
        }
        else
            done = ui::key_exits_popup(lastch, true);
        return true;
    });

#ifdef USE_TILE_WEB
    tiles.json_open_object();
    if (tile)
    {
        tiles.json_open_object("tile");
        tiles.json_write_int("t", tile->tile);
        tiles.json_write_int("tex", get_tile_texture(tile->tile));
        if (tile->ymax != TILE_Y)
            tiles.json_write_int("ymax", tile->ymax);
        tiles.json_close_object();
    }
    tiles.json_write_string("title", inf.title);
    tiles.json_write_string("prefix", inf.prefix);
    tiles.json_write_string("suffix", inf.suffix);
    tiles.json_write_string("footer", inf.footer);
    tiles.json_write_string("quote", inf.quote);
    tiles.json_write_string("body", inf.body.str());
    tiles.push_ui_layout("describe-generic", 0);
    popup->on_layout_pop([](){ tiles.pop_ui_layout(); });
#endif

    ui::run_layout(std::move(popup), done);

    return lastch;
}

string process_description(const describe_info &inf, bool include_title)
{
    string desc;
    if (!inf.prefix.empty())
        desc += "\n\n" + trimmed_string(filtered_lang(inf.prefix));
    if (!inf.title.empty() && include_title)
        desc += "\n\n" + trimmed_string(filtered_lang(inf.title));
    desc += "\n\n" + trimmed_string(filtered_lang(inf.body.str()));
    if (!inf.suffix.empty())
        desc += "\n\n" + trimmed_string(filtered_lang(inf.suffix));
    if (!inf.footer.empty())
        desc += "\n\n" + trimmed_string(filtered_lang(inf.footer));
    trim_string(desc);
    return desc;
}

// Format an ego or artprop description, wrapping the description within a
// column defined by the length of the name (usually pre-padded with whitespace).
//
// XXX: Assumes the output has at least 80 characters of width. This is true by
//      default in most versions, but it is possible to shrink a webtiles window
//      small enough to make this false. However, that is generally past the
//      point where other parts of the UI also start being unreadable, so this
//      seems acceptable.
static string _format_prop_desc(string prop_name, string prop_desc)
{
    // XXX: It is possible some Android layouts are too small to wrap properly
    //      to 80 characters (and I am currently not certain how to check on my
    //      own), so let's just not do any justification.
#ifdef USE_TILE_LOCAL
    if (tiles.is_using_small_layout())
        return prop_name + prop_desc;
#endif

    const int name_len = strwidth(prop_name);
    linebreak_string(prop_desc, 80 - name_len);
    string padding = string(name_len, ' ');
    string justified_desc = replace_all(prop_desc, "\n", "\n" + padding);

    return prop_name + justified_desc;
}

const char* jewellery_base_ability_string(int subtype)
{
    switch (subtype)
    {
#if TAG_MAJOR_VERSION == 34
    case RING_SUSTAIN_ATTRIBUTES:
    case RING_TELEPORTATION:
    case RING_TELEPORT_CONTROL:
    case AMU_THE_GOURMAND:
    case AMU_HARM:
    case AMU_CONSERVATION:
    case AMU_CONTROLLED_FLIGHT:
    case AMU_INACCURACY:
#endif
    case AMU_GUARDIAN_SPIRIT:
    case AMU_FAITH:
    case AMU_REFLECTION:
    case AMU_WILDSHAPE:
    case AMU_CHEMISTRY:
    case AMU_DISSIPATION:
        return jewellery_effect_name(subtype, true);
    }
    return "";
}

/// How to display props of a given type?
enum class prop_note
{
    /// The raw numeral; e.g "Slay+3", "Int-1"
    numeral,
    /// Plusses and minuses; "rF-", "rC++"
    symbolic,
    /// Don't note the number; e.g. "rMut"
    plain,
};

struct property_descriptor
{
    artefact_prop_type property;
    const char* desc;           // If it contains %d, will be replaced by value.
    prop_note display_type;
};

// TODO: the prop_note values seem at least partly redundant with value_types
// on the regular artefact prop data? Could this be refactored into that
// structure?
static const vector<property_descriptor> & _get_all_artp_desc_data()
{
    static vector<property_descriptor> data =
    {
        { ARTP_AC,
            "It affects your AC (%d).",
            prop_note::numeral },
        { ARTP_EVASION,
            "It affects your evasion (%d).",
            prop_note::numeral },
        { ARTP_STRENGTH,
            "It affects your strength (%d).",
            prop_note::numeral },
        { ARTP_INTELLIGENCE,
            "It affects your intelligence (%d).",
            prop_note::numeral },
        { ARTP_DEXTERITY,
            "It affects your dexterity (%d).",
            prop_note::numeral },
        { ARTP_SLAYING,
            "It affects your accuracy & damage with ranged weapons and melee (%d).",
            prop_note::numeral },
        { ARTP_FIRE,
            "fire",
            prop_note::symbolic },
        { ARTP_COLD,
            "cold",
            prop_note::symbolic },
        { ARTP_ELECTRICITY,
            "It insulates you from electricity.",
            prop_note::plain },
        { ARTP_POISON,
            "It protects you from poison.",
            prop_note::plain },
        { ARTP_NEGATIVE_ENERGY,
            "negative energy",
            prop_note::symbolic },
        { ARTP_WILLPOWER,
            "buggy willpower",
            prop_note::symbolic },
        { ARTP_HP,
            "It affects your health (%d).",
            prop_note::numeral },
        { ARTP_MAGICAL_POWER,
            "It affects your magic capacity (%d).",
            prop_note::numeral },
        { ARTP_SEE_INVISIBLE,
            "It lets you see invisible.",
            prop_note::plain },
        { ARTP_INVISIBLE,
            "It lets you turn invisible.",
            prop_note::plain },
        { ARTP_FLY,
            "It grants you flight.",
            prop_note::plain },
        { ARTP_BLINK,
            "It lets you blink.",
            prop_note::plain },
        { ARTP_NOISE,
            "It may make a loud noise when swung.",
            prop_note::plain },
        { ARTP_PREVENT_SPELLCASTING,
            "It prevents spellcasting.",
            prop_note::plain },
        { ARTP_PREVENT_TELEPORTATION,
            "It prevents most forms of teleportation.",
            prop_note::plain },
        { ARTP_ANGRY,
            "It berserks you when you make melee attacks (%d% chance).",
            prop_note::plain },
        { ARTP_CLARITY,
            "It protects you from confusion, rage, mesmerisation and fear.",
            prop_note::plain },
        { ARTP_CONTAM,
            "It causes magical contamination when unequipped.",
            prop_note::plain },
        { ARTP_RMSL,
            "It protects you from missiles.",
            prop_note::plain },
        { ARTP_REGENERATION,
            "It increases your rate of health regeneration.",
            prop_note::symbolic },
        { ARTP_RCORR,
            "It protects you from acid and corrosion.",
            prop_note::plain },
        { ARTP_RMUT,
            "It protects you from mutation.",
            prop_note::plain },
        { ARTP_CORRODE,
            "It may corrode you when you take damage.",
            prop_note::plain },
        { ARTP_DRAIN,
            "It drains your maximum health when unequipped.",
            prop_note::plain },
        { ARTP_SLOW,
            "It may slow you when you take damage.",
            prop_note::plain },
        { ARTP_FRAGILE,
            "It will be destroyed if unequipped.",
            prop_note::plain },
        { ARTP_SHIELDING,
            "It affects your SH (%d).",
            prop_note::numeral },
        { ARTP_HARM,
            "It increases damage dealt and taken.",
            prop_note::plain },
        { ARTP_RAMPAGING,
            "It causes one to take an extra step when moving towards enemies, "
            "briefly stunning them if this results in an attack.",
            prop_note::plain },
        { ARTP_STEALTH,
            "buggy stealth",
            prop_note::symbolic },
        { ARTP_ARCHMAGI,
            "It increases the power of your magical spells.",
            prop_note::plain },
        { ARTP_ENHANCE_CONJ,
            "It increases the power of your Conjurations spells.",
            prop_note::plain },
        { ARTP_ENHANCE_HEXES,
            "It increases the power of your Hexes spells.",
            prop_note::plain },
        { ARTP_ENHANCE_SUMM,
            "It increases the power of your Summonings spells.",
            prop_note::plain },
        { ARTP_ENHANCE_NECRO,
            "It increases the power of your Necromancy spells.",
            prop_note::plain },
        { ARTP_ENHANCE_TLOC,
            "It increases the power of your Translocations spells.",
            prop_note::plain },
        { ARTP_ENHANCE_FIRE,
            "It increases the power of your Fire spells.",
            prop_note::plain },
        { ARTP_ENHANCE_ICE,
            "It increases the power of your Ice spells.",
            prop_note::plain },
        { ARTP_ENHANCE_AIR,
            "It increases the power of your Air spells.",
            prop_note::plain },
        { ARTP_ENHANCE_EARTH,
            "It increases the power of your Earth spells.",
            prop_note::plain },
        { ARTP_ENHANCE_ALCHEMY,
            "It increases the power of your Alchemy spells.",
            prop_note::plain },
        { ARTP_ENHANCE_FORGECRAFT,
            "It increases the power of your Forgecraft spells.",
            prop_note::plain },
        { ARTP_ACROBAT,
            "It increases your evasion after moving or waiting.",
            prop_note::plain },
        { ARTP_MANA_REGENERATION,
            "It increases your rate of magic regeneration.",
            prop_note::symbolic },
        { ARTP_WIZARDRY,
            "It increases the success rate of your magical spells.",
            prop_note::plain },
        { ARTP_SILENCE,
            "It may silence you when you take damage.",
            prop_note::plain },
        { ARTP_BANE,
            "It inflicts you with a random bane when you equip it.",
            prop_note::plain },
        { ARTP_CHAOS_GUARD,
            "It may inflict chaotic effects on those who attack you.",
            prop_note::plain },
        { ARTP_CHAOS_STRIKE,
            "It may inflict chaos on those you attack in melee.",
            prop_note::plain },
    };
    return data;
}

static string _randart_prop_abbrev(artefact_prop_type prop, int val)
{
    const property_descriptor &ann = _get_artp_desc_data(prop);
    switch (ann.display_type)
    {
    case prop_note::numeral: // e.g. AC+4
        return make_stringf("%s%+d", artp_name(prop), val);
    case prop_note::symbolic: // e.g. F++
    {
        const char symbol = val > 0 ? '+' : '-';
        if (val > 4)
            return make_stringf("%s%c%d", artp_name(prop), symbol, abs(val));
        else
            return make_stringf("%s%s", artp_name(prop), string(abs(val), symbol).c_str());
    }
    case prop_note::plain: // e.g. rPois or SInv
        return artp_name(prop);
    }
    return "buggy";
}

static const vector<artefact_prop_type> artprop_annotation_order =
{
    // (Generally) negative attributes
    // These come first, so they don't get chopped off!
    ARTP_PREVENT_SPELLCASTING,
    ARTP_PREVENT_TELEPORTATION,
    ARTP_BANE,
    ARTP_CONTAM,
    ARTP_ANGRY,
    ARTP_NOISE,
    ARTP_HARM,
    ARTP_RAMPAGING,
    ARTP_ACROBAT,
    ARTP_CORRODE,
    ARTP_DRAIN,
    ARTP_SLOW,
    ARTP_SILENCE,
    ARTP_FRAGILE,

    // Evokable abilities come second
    ARTP_BLINK,
    ARTP_INVISIBLE,
    ARTP_FLY,

    // Resists, also really important
    ARTP_ELECTRICITY,
    ARTP_POISON,
    ARTP_FIRE,
    ARTP_COLD,
    ARTP_NEGATIVE_ENERGY,
    ARTP_WILLPOWER,
    ARTP_REGENERATION,
    ARTP_MANA_REGENERATION,
    ARTP_RMUT,
    ARTP_RCORR,

    // Quantitative attributes
    ARTP_HP,
    ARTP_MAGICAL_POWER,
    ARTP_WIZARDRY,
    ARTP_AC,
    ARTP_EVASION,
    ARTP_STRENGTH,
    ARTP_INTELLIGENCE,
    ARTP_DEXTERITY,
    ARTP_SLAYING,
    ARTP_SHIELDING,

    // Qualitative attributes (and Stealth)
    ARTP_SEE_INVISIBLE,
    ARTP_STEALTH,
    ARTP_CLARITY,
    ARTP_RMSL,

    // spell enhancers
    ARTP_ARCHMAGI,
    ARTP_ENHANCE_CONJ,
    ARTP_ENHANCE_HEXES,
    ARTP_ENHANCE_SUMM,
    ARTP_ENHANCE_NECRO,
    ARTP_ENHANCE_FORGECRAFT,
    ARTP_ENHANCE_TLOC,
    ARTP_ENHANCE_FIRE,
    ARTP_ENHANCE_ICE,
    ARTP_ENHANCE_AIR,
    ARTP_ENHANCE_EARTH,
    ARTP_ENHANCE_ALCHEMY,

    // List after other artprops (since it's harder to list it before all
    // unrand-specific props).
    ARTP_CHAOS_GUARD,
    ARTP_CHAOS_STRIKE,
};

static vector<string> _randart_propnames(const item_def& item,
                                         bool no_comma = false)
{
    vector<string> propnames;

    if (!item.is_identified())
        return propnames;

    artefact_properties_t  proprt;
    artefact_desc_properties(item, proprt);

    const unrandart_entry *entry = nullptr;
    if (is_unrandom_artefact(item))
    {
        entry = get_unrand_entry(item.unrand_idx);

        // Chaotic weapons get a second 'fake' brand that must be noted this
        // way, but chaotic armour get an actual artprop that is listed normally.
        if (testbits(item.flags, ISFLAG_CHAOTIC) && item.base_type == OBJ_WEAPONS)
            propnames.push_back("chaos,");
    }
    const bool skip_ego = is_unrandom_artefact(item)
                          && entry && entry->flags & UNRAND_FLAG_SKIP_EGO;

    // For randart jewellery, note the base jewellery type if it's not
    // covered by artefact_desc_properties()
    if (item.base_type == OBJ_JEWELLERY && item.is_identified() && !skip_ego)
    {
        const char* type = jewellery_base_ability_string(item.sub_type);
        if (*type)
            propnames.push_back(type);
    }
    else if (!skip_ego)
    {
        string ego;
        if (item.base_type == OBJ_WEAPONS)
            ego = weapon_brand_name(item, true);
        else if (item.base_type == OBJ_ARMOUR)
            ego = armour_ego_name(item, true);
        else if (item.base_type == OBJ_GIZMOS)
            ego = gizmo_effect_name(item.brand);
        if (!ego.empty())
        {
            // XXX: Ugly hack for adding a comma if needed.
            bool extra_props = false;
            for (const artefact_prop_type &other_prop : artprop_annotation_order)
                if (other_prop != ARTP_BRAND)
                {
                    extra_props = true;
                    break;
                }

            if (!no_comma && extra_props
                || is_unrandom_artefact(item)
                   && entry && entry->inscrip != nullptr)
            {
                ego += ",";
            }

            propnames.push_back(ego);
        }
    }

    if (is_unrandom_artefact(item) && entry && entry->inscrip != nullptr)
        propnames.push_back(entry->inscrip);

    for (const artefact_prop_type &prop : artprop_annotation_order)
    {
        const int val = proprt[prop];
        if (val == 0)
            continue;

        propnames.push_back(_randart_prop_abbrev(prop, val));
    }

    return propnames;
}

string artefact_inscription(const item_def& item)
{
    if (item.base_type == OBJ_BOOKS)
        return "";

    const vector<string> propnames = _randart_propnames(item);

    string insc = comma_separated_line(propnames.begin(), propnames.end(),
                                       " ", " ");
    if (!insc.empty() && insc[insc.length() - 1] == ',')
        insc.erase(insc.length() - 1);
    return insc;
}

void add_inscription(item_def &item, string inscrip)
{
    if (!item.inscription.empty())
    {
        if (ends_with(item.inscription, ","))
            item.inscription += " ";
        else
            item.inscription += ", ";
    }

    item.inscription += inscrip;
}

static const char* _jewellery_base_ability_description(int subtype)
{
    switch (subtype)
    {
#if TAG_MAJOR_VERSION == 34
    case RING_SUSTAIN_ATTRIBUTES:
        return "It sustains your strength, intelligence and dexterity.";
    case RING_TELEPORTATION:
        return "It may teleport you next to monsters.";
    case RING_TELEPORT_CONTROL:
        return "It can be evoked for teleport control.";
    case AMU_THE_GOURMAND:
        return "It allows you to eat raw meat even when not hungry.";
    case AMU_HARM:
        return "It increases damage dealt and taken.";
    case AMU_CONSERVATION:
        return "It protects your inventory from destruction.";
    case AMU_CONTROLLED_FLIGHT:
        return "It allows you to control your flight when levitating.";
    case AMU_INACCURACY:
        return "It reduces the accuracy of all your attacks.";
#endif
    case AMU_GUARDIAN_SPIRIT:
        return "It causes incoming damage to be divided between your reserves "
               "of health and magic.";
    case AMU_FAITH:
        return "It allows you to gain divine favour quickly.";
    case AMU_REFLECTION:
        return "It reflects blocked missile attacks.";
    case AMU_WILDSHAPE:
        return "It improves your skill with shapeshifting (+5).";
    case AMU_CHEMISTRY:
        return "It restores some MP whenever you drink a potion and also enhances "
               "your alchemy spells.";
    case AMU_DISSIPATION:
        return "It reduces the duration of hostile enchantments and decays "
               "magical contamination more quickly.";
    }
    return "";
}

static const unordered_map<artefact_prop_type, property_descriptor, std::hash<int>> & _get_artp_desc_data_map()
{
    static bool init = false;
    static unordered_map<artefact_prop_type, property_descriptor, std::hash<int>> data_map;
    if (!init)
    {
        for (const auto &d : _get_all_artp_desc_data())
            data_map[d.property] = d;
        init = true;
    }
    return data_map;
}

static const property_descriptor & _get_artp_desc_data(artefact_prop_type p)
{
    const auto &data_map = _get_artp_desc_data_map();
    ASSERT(data_map.count(p));
    return data_map.at(p);
}

static const int MAX_ARTP_NAME_LEN = 10;

static string _padded_artp_name(artefact_prop_type prop, int val)
{
    // XX it would be nice to use a dynamic pad, but annoyingly, the constant
    // is used separately for egos.
    return make_stringf("%-*s", MAX_ARTP_NAME_LEN + 1,
        (_randart_prop_abbrev(prop, val) + ":").c_str());
}

void desc_randart_props(const item_def &item, vector<string> &lines)
{
    artefact_properties_t  proprt;
    artefact_desc_properties(item, proprt);

    if (!item.is_identified())
        return;

    for (artefact_prop_type prop : artprop_annotation_order)
    {
        const int stval = proprt[prop];
        if (stval == 0)
            continue;

        // these two have some custom string replacement
        if (prop == ARTP_WILLPOWER)
        {
            lines.push_back(make_stringf("%sIt %s%s your willpower.",
                     _padded_artp_name(ARTP_WILLPOWER, stval).c_str(),
                     (stval < -1 || stval > 1) ? "greatly " : "",
                     (stval < 0) ? "decreases" : "increases"));
            continue;
        }
        else if (prop == ARTP_STEALTH)
        {
            lines.push_back(make_stringf("%sIt makes you %s%s stealthy.",
                     _padded_artp_name(ARTP_STEALTH, stval).c_str(),
                     (stval < -1 || stval > 1) ? "much " : "",
                     (stval < 0) ? "less" : "more"));
            continue;
        }

        // otherwise, we use desc.desc in some form
        const property_descriptor& desc = _get_artp_desc_data(prop);
        string sdesc = desc.desc;

        if (sdesc.find("%d") != string::npos)
            sdesc = replace_all(sdesc, "%d", make_stringf("%+d", stval));

        if (desc.display_type == prop_note::symbolic
            && desc.property != ARTP_REGENERATION // symbolic, but no text modification
            && desc.property != ARTP_MANA_REGENERATION)
        {
            // for symbolic props, desc.desc is just the resist name, need
            // to fill in to get a complete sentence
            const int idx = max(min(stval + 3, 6), 0);

            const char* prefixes[] =
            {
                "It makes you extremely vulnerable to ", // XX these two are worded badly? are they even used?
                "It makes you very vulnerable to ",
                "It makes you vulnerable to ",
                "Buggy descriptor!",
                "It protects you from ",
                "It greatly protects you from ",
                "It renders you almost immune to "
            };
            sdesc = prefixes[idx] + sdesc + '.';
        }

        lines.push_back(_format_prop_desc(_padded_artp_name(desc.property, stval), sdesc.c_str()));
    }
}

static string _desc_randart_jewel(const item_def &item)
{
    // why are these specially hardcoded?
    const char* type = jewellery_base_ability_string(item.sub_type);
    const char* desc = _jewellery_base_ability_description(item.sub_type);
    if (!*desc)
        return "";
    if (!*type)
    {
        // if this case happens, the formatting can get mixed with
        // DBRANDS in weird ways
        return string(desc);
    }
    return _format_prop_desc(make_stringf("%-*s", MAX_ARTP_NAME_LEN + 1,
                              (string(type) + ":").c_str()), desc);
}

static string _randart_descrip(const item_def &item)
{
    vector<string> lines;

    // Give a short description of the base type, for base types with no
    // corresponding ARTP.
    if (item.base_type == OBJ_JEWELLERY && item.is_identified())
    {
        const string jewel_desc = _desc_randart_jewel(item);
        if (!jewel_desc.empty())
            lines.push_back(jewel_desc);
    }

    desc_randart_props(item, lines);
    return join_strings(lines.begin(), lines.end(), "\n");
}

static string _format_dbrand(string dbrand)
{
    vector<string> out;

    vector<string> lines = split_string("\n", dbrand);
    for (const auto &l : lines)
    {
        vector<string> brand = split_string(":", l, true, false, 1);
        if (brand.size() == 0)
            continue;
        if (brand.size() == 1)
            out.push_back(brand[0]);
        else
        {
            ASSERT(brand.size() == 2);
            const string &desc = brand[1];
            const int prefix_min_len = MAX_ARTP_NAME_LEN + 1;
            const string pre = padded_str(brand[0] + ": ", prefix_min_len);
            out.push_back(_format_prop_desc(pre, desc));
        }
    }
    return join_strings(out.begin(), out.end(), "\n");
}

// If item is an unrandart with a DESCRIP field, return its contents.
// Otherwise, return "".
static string _artefact_descrip(const item_def &item)
{
    if (!is_artefact(item))
        return "";

    ostringstream out;
    if (is_unrandom_artefact(item))
    {
        bool need_newline = false;
        auto entry = get_unrand_entry(item.unrand_idx);
        // Weapons have brands added earlier.
        if (entry->dbrand
            && item.base_type != OBJ_WEAPONS
            && item.base_type != OBJ_STAVES)
        {
            out << _format_dbrand(entry->dbrand);
            need_newline = true;
        }
        if (entry->descrip)
        {
            out << (need_newline ? "\n" : "") << _format_dbrand(entry->descrip);
            need_newline = true;
        }
        if (!_randart_descrip(item).empty())
            out << (need_newline ? "\n" : "") << _randart_descrip(item);
    }
    else
        out << _randart_descrip(item);

    return out.str();
}

/**
 * How should this panlord be described?
 *
 * @param name   The panlord's name; used as a seed for its appearance.
 * @param flying Whether the panlord can fly.
 * @returns a string including a description of its head, its body, its flight
 *          mode (if any), and how it smells or looks.
 */
static string _describe_demon(const string& name, bool flying, colour_t colour,
                              const string& descriptor)
{
    const uint32_t seed = hash32(&name[0], name.size());
    #define HRANDOM_ELEMENT(arr, id) arr[hash_with_seed(ARRAYSZ(arr), seed, id)]

    static const char* body_types[] =
    {
        "armoured",
        "vast, spindly",
        "fat",
        "obese",
        "muscular",
        "spiked",
        "splotchy",
        "slender",
        "tentacled",
        "emaciated",
        "bug-like",
        "skeletal",
        "mantis",
        "slithering",
    };

    static const char* wing_names[] =
    {
        "with small, bat-like wings",
        "with bony wings",
        "with sharp, metallic wings",
        "with the wings of a moth",
        "with thin, membranous wings",
        "with dragonfly wings",
        "with large, powerful wings",
        "with fluttering wings",
        "with great, sinister wings",
        "with hideous, tattered wings",
        "with sparrow-like wings",
        "with hooked wings",
        "with strange knobs attached",
        "which hovers in mid-air",
        "with sacs of gas hanging from its back",
    };

    const char* head_names[] =
    {
        "a cubic structure in place of a head",
        "a brain for a head",
        "a hideous tangle of tentacles for a mouth",
        "the head of an elephant",
        "an eyeball for a head",
        "wears a helmet over its head",
        "a horn in place of a head",
        "a thick, horned head",
        "the head of a horse",
        "a vicious glare",
        "snakes for hair",
        "the face of a baboon",
        "the head of a mouse",
        "a ram's head",
        "the head of a rhino",
        "eerily human features",
        "a gigantic mouth",
        "a mass of tentacles growing from its neck",
        "a thin, worm-like head",
        "huge, compound eyes",
        "the head of a frog",
        "an insectoid head",
        "a great mass of hair",
        "a skull for a head",
        "a cow's skull for a head",
        "the head of a bird",
        "a large fungus growing from its neck",
        "an ominous eye at the end of a thin stalk",
        "a face from nightmares",
    };

    static const char* misc_descs[] =
    {
        " It seethes with hatred of the living.",
        " Tiny orange flames dance around it.",
        " Tiny purple flames dance around it.",
        " It is surrounded by a weird haze.",
        " It glows with a malevolent light.",
        " It looks incredibly angry.",
        " It oozes with slime.",
        " It dribbles constantly.",
        " Mould grows all over it.",
        " Its body is covered in fungus.",
        " It is covered with lank hair.",
        " It looks diseased.",
        " It looks as frightened of you as you are of it.",
        " It moves in a series of hideous convulsions.",
        " It moves with an unearthly grace.",
        " It leaves a glistening oily trail.",
        " It shimmers before your eyes.",
        " It is surrounded by a brilliant glow.",
        " It radiates an aura of extreme power.",
        " It seems utterly heartbroken.",
        " It seems filled with irrepressible glee.",
        " It constantly shivers and twitches.",
        " Blue sparks crawl across its body.",
        " It seems uncertain.",
        " A cloud of flies swarms around it.",
        " The air around it ripples with heat.",
        " Crystalline structures grow on everything near it.",
        " It appears supremely confident.",
        " Its skin is covered in a network of cracks.",
        " Its skin has a disgusting oily sheen.",
        " It seems somehow familiar.",
        " It is somehow always in shadow.",
        " It is difficult to look away.",
        " It is constantly speaking in tongues.",
        " It babbles unendingly.",
        " Its body is scourged by damnation.",
        " Its body is extensively scarred.",
        " You find it difficult to look away.",
        " Oddly mechanical noises accompany its jarring movements.",
        " Its skin looks unnervingly wrinkled.",
    };

    static const char* smell_descs[] =
    {
        " It smells of brimstone.",
        " It is surrounded by a sickening stench.",
        " It smells of rotting flesh.",
        " It stinks of death.",
        " It stinks of decay.",
        " It smells delicious!",
    };

    ostringstream description;

    if (!descriptor.empty())
        description << "One of the " << descriptor << " lords of Pandemonium, " << name << " has ";
    else
        description << "One of the many lords of Pandemonium, " << name << " has ";

    description << article_a(HRANDOM_ELEMENT(body_types, 2));
    // ETC_RANDOM is also possible, handled later
    if (colour >= 0 && colour < NUM_TERM_COLOURS)
        description << " " << colour_to_str(colour, true);
    description << " body ";

    if (flying)
    {
        description << HRANDOM_ELEMENT(wing_names, 3);
        description << " ";
    }

    description << "and ";
    description << HRANDOM_ELEMENT(head_names, 1) << ".";

    if (!hash_with_seed(5, seed, 4) && you.can_smell()) // 20%
        description << HRANDOM_ELEMENT(smell_descs, 5);

    if (hash_with_seed(2, seed, 6)) // 50%
        description << HRANDOM_ELEMENT(misc_descs, 6);

    if (colour == ETC_RANDOM)
        description << " It changes colour whenever you look at it.";

    if (!descriptor.empty())
        description << "\n\nIt seems like it would really prefer not to be here right now.";

    return description.str();
}

/**
 * Describe a given mutant beast's tier.
 *
 * @param tier      The mutant_beast_tier of the beast in question.
 * @return          A string describing the tier; e.g.
 *              "It is a juvenile, out of the larval stage but still below its
 *              mature strength."
 */
static string _describe_mutant_beast_tier(int tier)
{
    static const string tier_descs[] = {
        "It is of an unusually buggy age.",
        "It is larval and weak, freshly emerged from its mother's pouch.",
        "It is a juvenile, no longer larval but below its mature strength.",
        "It is mature, stronger than a juvenile but weaker than its elders.",
        "It is an elder, stronger than mature beasts.",
        "It is a primal beast, the most powerful of its kind.",
    };
    COMPILE_CHECK(ARRAYSZ(tier_descs) == NUM_BEAST_TIERS);

    ASSERT_RANGE(tier, 0, NUM_BEAST_TIERS);
    return tier_descs[tier];
}


/**
 * Describe a given mutant beast's facets.
 *
 * @param facets    A vector of the mutant_beast_facets in question.
 * @return          A string describing the facets; e.g.
 *              "It flies and flits around unpredictably, and its breath
 *               smoulders ominously."
 */
static string _describe_mutant_beast_facets(const CrawlVector &facets)
{
    static const string facet_descs[] = {
        " seems unusually buggy.",
        " sports a set of venomous tails",
        " flies swiftly and unpredictably",
        "s breath smoulders ominously",
        " is covered with eyes and tentacles",
        " flickers and crackles with electricity",
        " is covered in dense fur and muscle",
    };
    COMPILE_CHECK(ARRAYSZ(facet_descs) == NUM_BEAST_FACETS);

    if (facets.size() == 0)
        return "";

    return "It" + comma_separated_fn(begin(facets), end(facets),
                      [] (const CrawlStoreValue &sv) -> string {
                          const int facet = sv.get_int();
                          ASSERT_RANGE(facet, 0, NUM_BEAST_FACETS);
                          return facet_descs[facet];
                      }, ", and it", ", it")
           + ".";

}

/**
 * Describe a given mutant beast's special characteristics: its tier & facets.
 *
 * @param mi    The player-visible information about the monster in question.
 * @return      A string describing the monster; e.g.
 *              "It is a juvenile, out of the larval stage but still below its
 *              mature strength. It flies and flits around unpredictably, and
 *              its breath has a tendency to ignite when angered."
 */
static string _describe_mutant_beast(const monster_info &mi)
{
    const int xl = mi.props[MUTANT_BEAST_TIER].get_short();
    const int tier = mutant_beast_tier(xl);
    const CrawlVector facets = mi.props[MUTANT_BEAST_FACETS].get_vector();
    return _describe_mutant_beast_facets(facets)
           + " " + _describe_mutant_beast_tier(tier);
}

/**
 * Is the item associated with some specific training goal?  (E.g. mindelay)
 *
 * @return the goal, or 0 if there is none, scaled by 10.
 */
static int _item_training_target(const item_def &item)
{
    const int throw_dam = property(item, PWPN_DAMAGE);
    if (item.base_type == OBJ_WEAPONS || item.base_type == OBJ_STAVES)
        return weapon_min_delay_skill(item) * 10;
    if (item.base_type == OBJ_MISSILES && is_throwable(&you, item))
        return (((10 + throw_dam / 2) - FASTEST_PLAYER_THROWING_SPEED) * 2) * 10;
    if (item.base_type == OBJ_TALISMANS)
    {
        // Train to minimum level if below it, else maximum level.
        int current_skill = get_form(form_for_talisman(item))->get_level(10);
        int min_skill = get_form(form_for_talisman(item))->min_skill * 10;
        int max_skill = get_form(form_for_talisman(item))->max_skill * 10;
        return current_skill < min_skill ? min_skill : max_skill;
    }
    if (item.base_type == OBJ_BAUBLES)
    {
        if (item.sub_type == BAUBLE_FLUX)
            return get_form(transformation::flux)->min_skill * 10;
        else if (item.sub_type == BAUBLE_CENTIPEDE)
            return CENTIPEDE_BAUBLE_MINSKILL;
    }
    return 0;
}

/**
 * Does an item improve with training some skill?
 *
 * @return the skill, or SK_NONE if there is none. Note: SK_NONE is *not* 0.
 */
static skill_type _item_training_skill(const item_def &item)
{
    if (item.base_type == OBJ_WEAPONS || item.base_type == OBJ_STAVES)
        return item_attack_skill(item);
    if (is_shield(item))
        return SK_SHIELDS; // shields are armour, so do shields before armour
    if (item.base_type == OBJ_ARMOUR)
        return SK_ARMOUR;
    if (item.base_type == OBJ_MISSILES && is_throwable(&you, item))
        return SK_THROWING;
    if (item.base_type == OBJ_TALISMANS || item.base_type == OBJ_BAUBLES)
        return SK_SHAPESHIFTING;
    if (item_ever_evokable(item)) // not very accurate
        return SK_EVOCATIONS;
    return SK_NONE;
}

/**
 * Return whether the character is below a plausible training target for an
 * item.
 *
 * @param item the item to check.
 * @param ignore_current if false, return false if there already is a higher
 *        target set for this skill.
 */
static bool _is_below_training_target(const item_def &item, bool ignore_current)
{
    if (!crawl_state.need_save || is_useless_item(item))
        return false;

    const skill_type skill = _item_training_skill(item);
    if (skill == SK_NONE)
        return false;

    const int target = min(_item_training_target(item), 270);

    return target && !is_useless_skill(skill)
       && you.skill(skill, 10, false, false) < target
       && (ignore_current || you.get_training_target(skill) < target);
}


/**
 * Produce the "Your skill:" line for item descriptions where specific skill targets
 * are relevant (weapons, missiles)
 *
 * @param skill the skill to look at.
 * @param show_target_button whether to show the button for setting a skill target.
 * @param scaled_target a target, scaled by 10, to use when describing the button.
 */
static string _your_skill_desc(skill_type skill, bool show_target_button,
                               int scaled_target, string padding = "")
{
    if (!crawl_state.need_save || skill == SK_NONE)
        return "";
    string target_button_desc = "";
    int min_scaled_target = min(scaled_target, 270);
    if (show_target_button &&
            you.get_training_target(skill) < min_scaled_target)
    {
        target_button_desc = make_stringf(
            "; use <white>(s)</white> to set %d.%d as a target for %s.",
                                min_scaled_target / 10, min_scaled_target % 10,
                                skill_name(skill));
    }
    int you_skill_temp = you.skill(skill, 10);
    int you_skill = you.skill(skill, 10, false, false);

    return make_stringf("Your %sskill: %s%d.%d%s",
                            (you_skill_temp != you_skill ? "(base) " : ""),
                            padding.c_str(), you_skill / 10, you_skill % 10,
                            target_button_desc.c_str());
}

static string _xl_cost_desc(int experience)
{
    const int level_diff = xp_to_level_diff(experience / 10, 10);
    return make_stringf("%s %d.%d XLs",
                        (you.experience_level + (level_diff + 9) / 10) > 27
                            ? "the equivalent of" : "about",
                        level_diff / 10, level_diff % 10);
}

/**
 * Produce a description of a skill target for items where specific targets are
 * relevant.
 *
 * @param skill the skill to look at.
 * @param scaled_target a skill level target, scaled by 10.
 * @param training a training value, from 0 to 100. Need not be the actual training
 * value.
 */
static string _skill_target_desc(skill_type skill, int scaled_target,
                                        unsigned int training, bool base)
{
    string description = "";
    scaled_target = min(scaled_target, 270);

    const bool max_training = (training == 100);
    const bool hypothetical = !crawl_state.need_save ||
                                    (training != you.training[skill]);

    const skill_diff diffs = skill_level_to_diffs(skill,
                                (double) scaled_target / 10, training, base);

    if (max_training)
        description += "At 100% training ";
    else if (!hypothetical)
    {
        description += make_stringf("At current training (%d%%) ",
                                        you.training[skill]);
    }
    else
        description += make_stringf("At a training level of %d%% ", training);

    description += make_stringf(
        "you %sreach %d.%d in %s.",
            hypothetical ? "would " : "",
            scaled_target / 10, scaled_target % 10,
            _xl_cost_desc(diffs.skill_experience).c_str());
    if (you.wizard)
    {
        description += make_stringf("\n    (%d xp, %d skp)",
                                    diffs.skill_experience, diffs.skill_points);
    }
    return description;
}

/**
 * Append two skill target descriptions: one for 100%, and one for the
 * current training rate.
 */
static void _append_skill_target_desc(string &description, skill_type skill,
                                        int scaled_target, int indent,
                                        bool base = false)
{
    const string prefix = "\n" + string(indent, ' ');
    scaled_target = min(scaled_target, 270);
    if (!base && skill_points_for_level(skill, scaled_target) < 0)
    {
        description += prefix + make_stringf("You cannot currently reach %d.%d.",
                                             scaled_target / 10,
                                             scaled_target % 10);
        return;
    }
    if (!you.has_mutation(MUT_DISTRIBUTED_TRAINING))
    {
        description += prefix + _skill_target_desc(skill, scaled_target, 100,
                                                   base);
    }
    if (you.training[skill] > 0 && you.training[skill] < 100)
    {
        description += prefix + _skill_target_desc(skill, scaled_target,
                                                   you.training[skill], base);
    }
}

static string _desc_attack_delay(const item_def &item)
{
    // Hide speed/heavy brand from unidentified weapons.
    item_def dummy = item;
    if (!item.is_identified())
    {
        dummy.brand = SPWPN_NORMAL;
        if (is_artefact(dummy))
            artefact_set_property(dummy, ARTP_BRAND, SPWPN_NORMAL);
    }

    const float cur_delay = round(you.attack_delay_with(&dummy).expected());

    return make_stringf("\n    Current attack delay: %.1f.", cur_delay / 10);
}

static string _describe_missile_dmg_brand(const item_def &item)
{
    switch (item.brand)
    {
    case SPMSL_POISONED:
    case SPMSL_CURARE:
    case SPMSL_SILVER:
    case SPMSL_CHAOS:
        break;
    default: // Other brands don't deal extra damage.
        return "";
    }
     const string brand_name = missile_brand_name(item, MBN_BRAND);

     if (brand_name.empty())
         return brand_name;

     return " + " + uppercase_first(brand_name);
}

string damage_rating(const item_def *item, int *rating_value)
{
    if (item && is_unrandom_artefact(*item, UNRAND_WOE))
    {
        if (rating_value)
            *rating_value = 666;

        return "your enemies will bleed and die for Makhleb.";
    }

    const bool thrown = item && item->base_type == OBJ_MISSILES;
    const bool archery = item && is_range_weapon(*item)
                              && you.wearing_ego(OBJ_ARMOUR, SPARM_ARCHERY);
    if (item && !thrown && !is_weapon(*item))
        return "0.";

    brand_type brand = SPWPN_NORMAL;
    if (!item)
        brand = get_form()->get_uc_brand();
    else if (item->is_identified() && !thrown)
        brand = get_weapon_brand(*item);

    // Would be great to have a breakdown of UC damage by skill, form, claws etc.
    const int base_dam = item ? property(*item, PWPN_DAMAGE)
                              : unarmed_base_damage(false);
    // This is just SPWPN_HEAVY.
    const int post_brand_dam = brand_adjust_weapon_damage(base_dam, brand, false);
    const int heavy_dam = post_brand_dam - base_dam;
    const int extra_base_dam = thrown ? throwing_base_damage_bonus(*item, false) :
                               !item ? unarmed_base_damage_bonus(false) :
                                    heavy_dam; // 0 for non-heavy weapons
    const skill_type skill = item ? _item_training_skill(*item) : SK_UNARMED_COMBAT;
    const int stat_mult = stat_modify_damage(100, skill);
    const bool use_str = weapon_uses_strength(skill);
    // Throwing weapons and UC only get a damage mult from Fighting skill,
    // not from Throwing/UC skill.
    const bool use_weapon_skill = item && !thrown;
    const int weapon_skill_mult = use_weapon_skill ? apply_weapon_skill(100, skill, false) : 100;
    const int skill_mult = apply_fighting_skill(weapon_skill_mult, false, false);

    const int slaying = you.slaying(thrown, false);
    const int ench = item && item->is_identified() ? item->plus : 0;
    const int plusses = slaying + ench;

    const int DAM_RATE_SCALE = 100;
    int rating = (base_dam + extra_base_dam) * DAM_RATE_SCALE;
    rating = stat_modify_damage(rating, skill);
    if (use_weapon_skill)
        rating = apply_weapon_skill(rating, skill, false);
    rating = apply_fighting_skill(rating, false, false);
    rating /= DAM_RATE_SCALE;
    rating += plusses;

    // this is a final damage multiplier, it applies after enchant
    if (archery)
        rating = player_archery_damage_bonus(rating, false);

    if (rating_value)
        *rating_value = rating;

    const string base_dam_desc = thrown ? make_stringf("[%d + %d (Thrw)]",
                                                       base_dam, extra_base_dam) :
                                  !item ? make_stringf("[%d + %d (UC)]",
                                                       base_dam, extra_base_dam) :
                   brand == SPWPN_HEAVY ? make_stringf("[%d + %d (Hvy)]",
                                                       base_dam, extra_base_dam) :
                                          make_stringf("%d", base_dam);

    string plusses_desc;
    if (plusses)
    {
        plusses_desc = make_stringf(" %s %d (%s)",
                                    plusses < 0 ? "-" : "+",
                                    abs(plusses),
                                    slaying && ench ? "Ench + Slay" :
                                               ench ? "Ench"
                                                    : "Slay");
    }

    const string dmg_brand_desc = thrown ? _describe_missile_dmg_brand(*item) : "";

    const string archery_bonus_string = archery ? make_stringf(" x %d%% (Archery)",
            100 + you.wearing_ego(OBJ_ARMOUR, SPARM_ARCHERY) * you.skill (SK_ARMOUR))
                                               : "";

    return make_stringf(
        "%d (Base %s x %d%% (%s) x %d%% (%s)%s)%s%s.",
        rating,
        base_dam_desc.c_str(),
        stat_mult,
        use_str ? "Str" : "Dex",
        skill_mult,
        use_weapon_skill ? "Skill" : "Fight",
        plusses_desc.c_str(),
        dmg_brand_desc.c_str(),
        archery_bonus_string.c_str());
}

static string _weapon_ego_key(brand_type ego)
{
    string verbose_ego_name = lowercase_first(brand_type_name(ego, false));
    string terse_ego_name = lowercase_first(brand_type_name(ego, true));
    string ego_key = verbose_ego_name + " (" + terse_ego_name + ") weapon ego";

    return ego_key;
}

/*
 * Given some name, return a weapon ego type. Tries to match the description as found in
 * special_weapon_type_name(), either terse or not. If `partial_matches` is set, it will fill the vector with
 * any partial matches it finds. If there is exactly one, will return this weapon ego, otherwise, will fail.
 *
 * @param partial_matches   an optional pointer to a vector, in case the consumer wants to do something
 *                          with the partial match results (e.g. show them to the user). If this is `nullptr`,
 *                          will accept only exact matches.
 *
 * @return the weapon ego type if successful, otherwise NUM_SPECIAL_WEAPONS if it can't find a single match.
 */
brand_type weapon_ego_from_name(string name, vector<brand_type> *partial_matches)
{
    brand_type wpn = NUM_SPECIAL_WEAPONS;

    string spec = lowercase_string(name);

    for (int i = 0; i < NUM_SPECIAL_WEAPONS; ++i)
    {
        brand_type bt = static_cast<brand_type>(i);
        const string bt_name_terse_c = brand_type_name(bt, true);
        const string bt_name_nonterse_c = brand_type_name(bt, false);
        if (bt_name_terse_c.empty() && bt_name_nonterse_c.empty())
            continue;
        const string bt_name_terse = lowercase_string(bt_name_terse_c);
        const string bt_name_nonterse = lowercase_string(bt_name_nonterse_c);

        const string full_bt_name = bt_name_nonterse + " (" + bt_name_terse + ")";
        if (spec == full_bt_name)
        {
            wpn = bt;
            break;
        }

        if (partial_matches && (strstr(spec.c_str(), bt_name_terse.c_str())
                                || strstr(spec.c_str(), bt_name_nonterse.c_str())))
        {
            partial_matches->push_back(bt);
        }
    }

    // If only one matching weapon ego, use that.
    if (partial_matches && wpn == NUM_SPECIAL_WEAPONS && partial_matches->size() == 1)
        return (*partial_matches)[0];

    return wpn;
}

// Check whether this item is actually in the player's inventory, rather than
// merely a copy of an inventory item (as stash search creates), which we must
// not interact with.
static bool _is_original_inventory_item(const item_def &item)
{
    return in_inventory(item)
           && item.link >= 0 && item.link <= ENDOFPACK
           && &item == &you.inv[item.link];
}

static void _append_skill_needed(string &description, const item_def &item,
                                 bool indent = true, string skill_padding = "")
{
    const skill_type skill = _item_training_skill(item);
    const int target_skill = _item_training_target(item);
    const bool below_target = _is_below_training_target(item, true);
    const bool can_set_target = below_target && _is_original_inventory_item(item)
                                && !you.has_mutation(MUT_DISTRIBUTED_TRAINING);
    const bool useful = !is_useless_item(item) && crawl_state.need_save;
    if (useful)
    {
        description += "\n";
        if (indent)
            description += "    ";
        description += _your_skill_desc(skill, can_set_target, target_skill,
                                        std::move(skill_padding));
    }

    if (below_target)
        _append_skill_target_desc(description, skill, target_skill, 4);
}

static void _append_penalty(string &description, const item_def *source,
                            const int penalty, const int penalty_scale)
{
    if (!source)
        return;
    description += "\n";
    description += uppercase_first(source->name(DESC_YOUR));

    if (penalty >= penalty_scale)
    {
        description += make_stringf(" slows your attacks with this weapon by %.1f",
                       penalty / (10.0f * penalty_scale));
    }
    else
        description += " slightly slows your attacks with this weapon";

    description += ".";
}

// Max damage from a magical staff with a given amount of staff & evo skill
static int _staff_max_damage(stave_type staff, int staff_skill, int evo_skill)
{
    return max(0, (2 * staff_skill + evo_skill) * staff_damage_mult(staff) / 80 - 1);
}

// Chance to activate the bonus staff damage, as a percentage.
static int _staff_proc_chance(int staff_skill, int evo_skill)
{
    int chance = (evo_skill * 200 + staff_skill * 100) / 30;

    if (chance > 100)
        return 100;

    return chance;
}

static string _staff_damage_type_string(stave_type staff)
{
    // "earth" tries to communicate the damage reduction when flying
    // XXX "conj" isn't a damage type, but we want to communicate
    // that the damage is flat staff bonus damage somehow.
    switch (staff)
    {
    case STAFF_FIRE:
        return "fire";
    case STAFF_COLD:
        return "cold";
    case STAFF_AIR:
        return "elec";
    case STAFF_EARTH:
        return "earth";
    case STAFF_NECROMANCY:
        return "pain";
    case STAFF_ALCHEMY:
        return "poison";
    case STAFF_CONJURATION:
        return "energy";
    default:
        return "buggy";
    }
}

static string _player_staff_damage_string(const item_def &item)
{
    // Sac artifice fully prevents staff bonus damage, even though you can
    // "normally" get some without training Evocations.
    if (you.get_mutation_level(MUT_NO_ARTIFICE))
    {
        return make_stringf("Your inability to use magical devices prevents you"
                            " from drawing on the full power of this staff in "
                            "melee.");
    }

    const stave_type staff = static_cast<stave_type>(item.sub_type);
    int staff_magic_skill = you.skill(staff_skill(staff));
    int evo_skill = you.skill(SK_EVOCATIONS);

    int proc_chance = _staff_proc_chance(staff_magic_skill, evo_skill);
    int maxdam = _staff_max_damage(staff, staff_magic_skill, you.skill(SK_EVOCATIONS));

    if (proc_chance == 0 || maxdam == 0)
    {
        return make_stringf("Your skills are insufficient to deal any "
                            "additional %s damage using this staff.",
                            _staff_damage_type_string(staff).c_str());
    }

    return make_stringf("At your current Evocations and %s skills, it has a "
                        "%d%% chance to deal up to %d additional %s damage%s.",
                        skill_name(staff_skill(staff)),
                        proc_chance,
                        maxdam,
                        _staff_damage_type_string(staff).c_str(),
                        staff == STAFF_EARTH ? " that is resisted by flying"
                        : "");
}

static void _append_weapon_stats(string &description, const item_def &item)
{
    const int base_dam = property(item, PWPN_DAMAGE);
    const int mindelay_skill = _item_training_target(item);

    if (is_unrandom_artefact(item, UNRAND_WOE))
    {
        const char *inf = Options.char_set == CSET_ASCII ? "inf" : "\u221e"; //"∞"
        description += make_stringf(
            "Base accuracy: %s  Base damage: %s  ",
            inf,
            inf);
    }
    else
    {
        description += make_stringf(
            "Base accuracy: %+d  Base damage: %d  ",
            property(item, PWPN_HIT),
            base_dam);
    }

    description += make_stringf(
        "Base attack delay: %.1f\n"
        "This weapon's minimum attack delay (%.1f) is reached at skill level %d.",
            (float) property(item, PWPN_SPEED) / 10,
            (float) weapon_min_delay(item, item.is_identified()) / 10,
            mindelay_skill / 10);

    _append_skill_needed(description, item);

    // Add penalties for armour and shield.
    const int penalty_scale = 20;
    vector<string> would_slow;
    if (is_slowed_by_armour(&item) && you_can_wear(SLOT_BODY_ARMOUR) != false)
    {
        const int body_armour_penalty =
            you.adjusted_body_armour_penalty(penalty_scale, true);
        if (body_armour_penalty)
        {
            _append_penalty(description, you.body_armour(),
                            body_armour_penalty, penalty_scale);
        }
        else
            would_slow.push_back("heavy armour");
    }

    const item_def *shield = you.shield();
    if (you.skill(SK_SHIELDS) < MAX_SKILL_LEVEL
        && you_can_wear(SLOT_OFFHAND) != false
        && you.hands_reqd(item) == HANDS_ONE)
    {
        if (shield)
        {
            _append_penalty(description, shield,
                            you.adjusted_shield_penalty(penalty_scale), penalty_scale);
        }
        else
            would_slow.push_back("a shield");
    }

    if (!would_slow.empty())
    {
        description += "\nWearing "
                       + comma_separated_line(would_slow.begin(),
                                              would_slow.end(), " or ")
                       + " would reduce your attack speed with this weapon.";
    }

    const bool want_player_stats = !is_useless_item(item) && crawl_state.need_save;
    if (want_player_stats)
    {
        description += _desc_attack_delay(item);
        description += "\nDamage rating: " + damage_rating(&item);
        if (item.base_type == OBJ_STAVES
            && item.is_identified()
            && staff_skill(static_cast<stave_type>(item.sub_type)) != SK_NONE)
        {
            description += "\n" + _player_staff_damage_string(item);
        }
    }

    const string brand_desc = _describe_weapon_brand(item);
    if (!brand_desc.empty())
    {
        const brand_type brand = get_weapon_brand(item);
        string brand_name = uppercase_first(brand_type_name(brand, true));
        // Hack to match artefact prop formatting.

        string fmt_name = make_stringf("\n\n%-*s",
                                        MAX_ARTP_NAME_LEN + 1,
                                        (brand_name + ":").c_str());

        description += _format_prop_desc(fmt_name, brand_desc);
    }
    if (is_unrandom_artefact(item))
    {
        auto entry = get_unrand_entry(item.unrand_idx);
        if (entry->dbrand)
        {
            description += make_stringf("\n%s%s",
                (brand_desc.empty() ? "\n" : ""),
                _format_dbrand(entry->dbrand).c_str());
        }
        // XXX: Would be nice if this wasn't duplicated
        if (testbits(item.flags, ISFLAG_CHAOTIC))
        {
            string ego_key = _weapon_ego_key(SPWPN_CHAOS);
            string ego_desc = getEgoString(ego_key);
            description += _format_prop_desc("\nChaotic:   ", ego_desc);
        }

        // XX spacing following brand and dbrand for randarts/unrands is a bit
        // inconsistent with other object types
    }
}

static string _handedness_string(const item_def &item)
{
    if (you.has_mutation(MUT_NO_GRASPING))
        return "\nYou are unable to wield it.";

    if (crawl_state.need_save
        && is_weapon_too_large(item, you.body_size(PSIZE_TORSO))
        && !you.has_mutation(MUT_QUADRUMANOUS))
    {
        return "\nIt is too large for you to wield.";
    }

    const bool quad = you.has_mutation(MUT_QUADRUMANOUS);
    string handname = species::hand_name(you.species);
    if (quad)
        handname += "-pair";

    string n;
    switch (you.hands_reqd(item))
    {
    case HANDS_ONE:
        n = "one";
        break;
    case HANDS_TWO:
        if (quad)
            handname = pluralise(handname);
        n = "two";
        break;
    }

    if (quad)
        return make_stringf("It is a weapon for %s %s.", n.c_str(), handname.c_str());
    else
    {
        return make_stringf("It is a %s-%s%s weapon.", n.c_str(),
            handname.c_str(),
            ends_with(handname, "e") ? "d" : "ed");
    }

}

static string _category_string(const item_def &item, bool monster)
{
    if (is_unrandom_artefact(item, UNRAND_LOCHABER_AXE))
        return ""; // handled in art-data DBRAND

    string description = "";
    description += "This ";
    if (is_unrandom_artefact(item))
        description += get_artefact_base_name(item);
    else
        description += "weapon";
    description += " falls into the";

    const skill_type skill = item_attack_skill(item);

    description +=
        make_stringf(" '%s' category. ",
                     skill == SK_FIGHTING ? "buggy" : skill_name(skill));

    switch (item_attack_skill(item))
    {
    case SK_POLEARMS:
        // TODO(PF): maybe remove this whole section for util/monster summaries..?
        description += "It has an extended reach";
        if (!monster)
            description += " (target with [<white>v</white>])";
        description += ". ";
        break;
    case SK_AXES:
        description += "It hits all enemies adjacent to the wielder";
        if (!is_unrandom_artefact(item, UNRAND_WOE))
            description += ", dealing less damage to those not targeted";
        description += ". ";
        break;
    case SK_SHORT_BLADES:
        {
            description += make_stringf(
                "It is%s good for stabbing helpless or unaware enemies. ",
                (item.sub_type == WPN_DAGGER) ? " extremely" : "");

        }
        break;
    default:
        break;
    }

    return description;
}

static string _describe_weapon_brand(const item_def &item)
{
    if (is_unrandom_artefact(item))
    {
        const unrandart_entry *entry = get_unrand_entry(item.unrand_idx);
        if (entry && entry->flags & UNRAND_FLAG_SKIP_EGO)
            return ""; // XXX FIXME
    }

    if (!item.is_identified())
        return "";

    const bool ranged = is_range_weapon(item);
    const int damtype = get_vorpal_type(item);
    const bool blade = !ranged && damtype == DVORP_SLICING || damtype == DVORP_CHOPPING;

    const brand_type ego = get_weapon_brand(item);
    string ego_key = _weapon_ego_key(ego);
    string ego_desc = getEgoString(ego_key);

    // Overrides for ranged weapons and blade weapons, if they exist.
    if (ranged)
    {
        string ranged_ego_desc = getEgoString(ego_key + " ranged");
        if (!ranged_ego_desc.empty())
            ego_desc = ranged_ego_desc;
    }
    if (blade)
    {
        string blade_ego_desc = getEgoString(ego_key + " blade");
        if (!blade_ego_desc.empty())
            ego_desc = blade_ego_desc;
    }

    if (ego == SPWPN_VALOUR)
    {
        dice_def dmg = zap_damage(ZAP_VALOUR_BEAM, property(item, PWPN_DAMAGE), false, false);
        ego_desc += make_stringf("The beam does %dd%d damage.", dmg.num, dmg.size);
    }

    return ego_desc;
}

static string _describe_point_change(float points)
{
    string point_diff_description;

    point_diff_description += make_stringf("%s by %.1f",
                                           points > 0 ? "increase" : "decrease",
                                           abs(points));

    return point_diff_description;
}

static string _describe_point_diff(int original,
                                   int changed,
                                   bool round_nearest = false,
                                   int scale = 100)
{
    string description;

    if (original == changed)
        return "remain unchanged";

    if (round_nearest)
    {
        original = original + scale / 20;
        changed = changed + scale / 20;
    }
    // Truncate to 1 decimal place.
    original = original / (scale / 10) * 10;
    changed = changed / (scale / 10) * 10;

    float difference = ((float)(changed - original)) / scale;

    description += _describe_point_change(difference);
    description += " (";
    description += make_stringf("%.1f", ((float)(original)) / scale);
    description += " -> ";
    description += make_stringf("%.1f", ((float)(changed)) / scale);
    description += ")";

    return description;
}

static string _equip_type_name(const item_def &item)
{
    if (item.base_type == OBJ_JEWELLERY)
    {
        if (jewellery_is_amulet(item))
            return "amulet";
        else
            return "ring";
    }

    return base_type_string(item.base_type);
}

static string _equipment_switchto_string(const item_def &item)
{
    if (item.base_type == OBJ_WEAPONS || item.base_type == OBJ_STAVES)
        return "wielding";
    // Not always the same verb used elsewhere, but "switch putting on" sounds weird
    else
        return "wearing";
}

static void _largest_spell_fail_change(
    const FixedVector<int, MAX_KNOWN_SPELLS> &cur_fail,
    const FixedVector<int, MAX_KNOWN_SPELLS> &next_fail,
    int &fail_change, int &visible_fail_change)
{
    fail_change = 0;
    visible_fail_change = 0;
    for (int i = 0; i < MAX_KNOWN_SPELLS; ++i)
    {
        if (cur_fail[i] != next_fail[i])
        {
            int new_fail_change = next_fail[i] - cur_fail[i];
            int new_visible_fail_change = failure_rate_to_int(next_fail[i])
                                            - failure_rate_to_int(cur_fail[i]);
            if (abs(new_fail_change) > abs(fail_change))
                fail_change = new_fail_change;
            if (abs(new_visible_fail_change) > abs(visible_fail_change))
                visible_fail_change = new_visible_fail_change;
        }
    }
}

/**
 * Describe how (un)equipping a piece of equipment might change the player's
 * AC/EV/SH, spell failure, and attack delay. We don't include temporary buffs
 * in this calculation.
 *
 * @param item    The item whose description we are writing.
 * @param remove  Whether the item is already equipped, and thus whether to
                  show the change solely from unequipping the item.
 * @return        The description.
 */
static string _equipment_property_change_description(const item_def &item,
                                                     bool remove = false)
{
    const player_stats cur = you.calc_stats(100);
    player_stats next;
    if (remove)
        next = you.preview_stats_without_specific_item(100, item);
    else if (item.base_type == OBJ_TALISMANS)
        next = you.preview_stats_in_specific_form(100, item);
    else
        next = you.preview_stats_with_specific_item(100, item);

    int fail_change, visible_fail_change;
    _largest_spell_fail_change(cur.fail, next.fail, fail_change,
                               visible_fail_change);

    // If we're previewing non-armour and there is no relevant change, print no
    // extra description at all (since almost all items of these types will
    // change nothing)
    if (cur.ac == next.ac && cur.ev == next.ev && cur.sh == next.sh
        && fail_change == 0
        && (cur.delay == next.delay || item.base_type == OBJ_WEAPONS)
        && (item.base_type != OBJ_ARMOUR || item.sub_type == ARM_ORB))
    {
        return "";
    }

    string description;
    description.reserve(100);
    description = "\n\n";

    if (remove)
    {
        description += "If you " + item_unequip_verb(item) + " this "
                        + _equip_type_name(item) + ":";
    }
    else if (item.base_type == OBJ_TALISMANS)
        description += "If you transformed using this talisman:";
    else if (item.base_type == OBJ_JEWELLERY && !jewellery_is_amulet(item))
        description += "If you were wearing this ring:";
    else if (item.base_type == OBJ_WEAPONS && you.has_mutation(MUT_WIELD_OFFHAND))
        description += "If you switch to wielding this weapon in your main hand:";
    else
    {
        description += "If you switch to " + _equipment_switchto_string(item)
                         + " this " + _equip_type_name(item) + ":";
    }

    // Always display AC line on proper armour, even if there is no change.
    //
    // For AC, EV and SH we round down rather than to the nearest 0.1, so that
    // displayed values match the one that will be shown if this is actually
    // equipped.
    if (item.base_type == OBJ_ARMOUR && get_armour_slot(item) != SLOT_OFFHAND
        || cur.ac != next.ac)
    {
        description += "\nYour AC would "
                       + _describe_point_diff(cur.ac, next.ac) + ".";
    }

    // Always display EV line on non-orb armour, even if there is no change
    // XXX perhaps this shouldn't display on basic aux armour?
    if (item.base_type == OBJ_ARMOUR && item.sub_type != ARM_ORB
        || cur.ev != next.ev)
    {
        description += "\nYour EV would "
                       + _describe_point_diff(cur.ev, next.ev) + ".";
    }

    // Always display SH line on shields, even if there is no change
    if (is_shield(item) || cur.sh != next.sh)
    {
        description += "\nYour SH would "
                       + _describe_point_diff(cur.sh, next.sh) + ".";
    }

    if (fail_change != 0)
    {
        description += "\nYour spell failure would ";
        description += (fail_change > 0) ? "worsen" : "improve";
        if (visible_fail_change == 0)
            description += " trivially.";
        else
        {
            description += make_stringf(" by up to %d%% (press '!' for details).",
                                    abs(visible_fail_change)).c_str();
        }
    }

    // Describe even an unchanged attack delay for shields, and for body armour
    // with a ranged weapon.
    //
    // Never describe it for weapons.
    const bool always_describe_delay = item.base_type == OBJ_ARMOUR
        && (is_shield(item)
            || (get_armour_slot(item) == SLOT_BODY_ARMOUR
                && is_slowed_by_armour(you.weapon())));
    if ((always_describe_delay || cur.delay != next.delay)
        && item.base_type != OBJ_WEAPONS)
    {
        // We round attack delay to the nearest aut to match what is displayed
        // elsewhere.
        description += "\nYour attack delay would "
            + _describe_point_diff(cur.delay / 10, next.delay / 10, true) + ".";
    }

    return description;
}

static FixedVector<int, MAX_KNOWN_SPELLS> _spell_fail_rates()
{
    FixedVector<int, MAX_KNOWN_SPELLS> fail;
    for (int i = 0; i < MAX_KNOWN_SPELLS; ++i)
        fail[i] = raw_spell_fail(you.spells[i]);
    return fail;
}

static string _spell_fail_change_list(FixedVector<int, MAX_KNOWN_SPELLS> cur_fail,
                                      FixedVector<int, MAX_KNOWN_SPELLS> new_fail,
                                      const string &condition)
{
    // Check if any spell failures changed.
    int fail_change = 0;
    for (int i = 0; i < MAX_KNOWN_SPELLS; ++i)
    {
        if (cur_fail[i] != new_fail[i])
        {
            fail_change = new_fail[i] - cur_fail[i];
            break;
        }
    }

    // If nothing changed, generate no text
    if (fail_change == 0)
        return "";

    // If they did, convert all failures into percentages to see whether any
    // change was non-trivial
    fail_change = 0;
    for (int i = 0; i < MAX_KNOWN_SPELLS; ++i)
    {
        if (cur_fail[i] == new_fail[i])
            continue;

        cur_fail[i] = failure_rate_to_int(cur_fail[i]);
        new_fail[i] = failure_rate_to_int(new_fail[i]);

        if (cur_fail[i] != new_fail[i])
            fail_change = cur_fail[i] - new_fail[i];
    }

    // If nothing changed *meaningfully*, generate no text
    if (fail_change == 0)
        return "";

    // Otherwise, generate a complete list of all non-trivial changes
    string desc;
    desc = make_stringf("%s, your spell failure would %s:\n",
                        condition.c_str(),
                        fail_change < 0 ? "worsen" : "improve");

    // Sort spells by degree of change in their fail rates (and then by
    // absolute fail rate after that)
    vector<pair<int, int>> spell_sort;
    for (int i = 0; i < MAX_KNOWN_SPELLS; ++i)
    {
        if (cur_fail[i] == new_fail[i])
            continue;

        spell_sort.push_back({i, abs(cur_fail[i] - new_fail[i])});
    }
    sort(spell_sort.begin( ), spell_sort.end( ),
            [cur_fail](const pair<int, int>& a, const pair<int, int>& b)
                { return cur_fail[a.first] > cur_fail[b.first];});
    sort(spell_sort.begin( ), spell_sort.end( ),
            [](const pair<int, int>& a, const pair<int, int>& b)
                { return a.second > b.second;});


    for (size_t i = 0; i < spell_sort.size(); ++i)
    {
        int index = spell_sort[i].first;

        int diff = new_fail[index] - cur_fail[index];
        string colour;
        if (diff > 20)
            colour = "magenta";
        else if (diff > 11)
            colour = "lightred";
        else if (diff > 5)
            colour = "yellow";
        else if (diff < -11)
            colour = "lightblue";
        else if (diff < -5)
            colour = "white";
        else
            colour = "lightgrey";

        string entry = make_stringf("<%s>%s%3d%%-> %3d%%</%s>\n",
                colour.c_str(),
                chop_string(spell_title(you.spells[index]), 32).c_str(),
                cur_fail[index], new_fail[index], colour.c_str());

        desc += entry;
    }

    return desc;
}

static string _spell_fail_change_description(const item_def &item,
                                             bool remove = false)
{
    FixedVector<int, MAX_KNOWN_SPELLS> new_fail;
    if (remove)
        new_fail = you.preview_stats_without_specific_item(100, item).fail;
    else if (item.base_type == OBJ_TALISMANS)
        new_fail = you.preview_stats_in_specific_form(100, item).fail;
    else
        new_fail = you.preview_stats_with_specific_item(100, item).fail;

    return _spell_fail_change_list(_spell_fail_rates(), new_fail,
                                   make_stringf("If you %s this item",
                                                remove ? "removed" : "equipped"));
}

static string _equipment_property_change(const item_def &item)
{
    string description;

    if (!item_is_equipped(item))
        description = _equipment_property_change_description(item);
    else
        description = _equipment_property_change_description(item, true);

    return description;
}

static string _describe_weapon(const item_def &item, bool verbose, bool monster)
{
    string description;

    description.reserve(200);

    description = "";

    if (verbose)
    {
        if (!monster)
            description += "\n\n";
        _append_weapon_stats(description, item);
    }

    string art_desc = _artefact_descrip(item);
    if (!art_desc.empty())
        description += "\n\n" + art_desc;

    if (verbose && crawl_state.need_save && can_equip_item(item)
        && item.is_identified())
    {
        description += _equipment_property_change(item);
    }

    if (verbose)
    {
        description += "\n\n" + _category_string(item, monster);
        description += _handedness_string(item);
    }

    if (!monster)
    {
        if (is_enchantable_weapon(item))
        {
            description += "\n\nIt can be maximally enchanted to +"
                           + to_string(MAX_WPN_ENCHANT) + ".";
        }
        else
            description += "\n\nIt cannot be enchanted further.";
    }

    return description;
}

static string _missile_ego_key(special_missile_type ego)
{
    string verbose_ego_name = lowercase_first(special_missile_type_name(ego, MBN_NAME));
    string terse_ego_name = lowercase_first(special_missile_type_name(ego, MBN_TERSE));
    string ego_key = verbose_ego_name + " (" + terse_ego_name + ") missile ego";

    return ego_key;
}

/*
 * Given some name, return a missile ego type. Tries to match the description as found in
 * special_missile_type_name(), either terse or not. If `partial_matches` is set, it will fill the vector with
 * any partial matches it finds. If there is exactly one, will return this missile ego, otherwise, will fail.
 *
 * @param partial_matches   an optional pointer to a vector, in case the consumer wants to do something
 *                          with the partial match results (e.g. show them to the user). If this is `nullptr`,
 *                          will accept only exact matches.
 *
 * @return the missile ego type if successful, otherwise NUM_SPECIAL_MISSILES if it can't find a single match.
 */
special_missile_type missile_ego_from_name(string name,
                                           vector<special_missile_type> *partial_matches)
{
    special_missile_type msl = NUM_SPECIAL_MISSILES;

    string spec = lowercase_string(name);

    for (int i = 0; i < NUM_SPECIAL_MISSILES; ++i)
    {
        special_missile_type smt = static_cast<special_missile_type>(i);
        const string smt_name_terse_c = special_missile_type_name(smt, MBN_TERSE);
        const string smt_name_nonterse_c = special_missile_type_name(smt, MBN_NAME);
        if (smt_name_terse_c.empty() && smt_name_nonterse_c.empty())
            continue;
        const string smt_name_terse = lowercase_string(smt_name_terse_c);
        const string smt_name_nonterse = lowercase_string(smt_name_nonterse_c);

        const string full_smt_name = smt_name_nonterse + " (" + smt_name_terse + ")";
        if (spec == full_smt_name)
        {
            msl = smt;
            break;
        }

        if (partial_matches && (strstr(spec.c_str(), smt_name_terse.c_str())
                                || strstr(spec.c_str(), smt_name_nonterse.c_str())))
        {
            partial_matches->push_back(smt);
        }
    }

    // If only one matching missile ego, use that.
    if (partial_matches && msl == NUM_SPECIAL_MISSILES && partial_matches->size() == 1)
        return (*partial_matches)[0];

    return msl;
}

static string _describe_ammo(const item_def &item)
{
    string description;

    description.reserve(64);

    const special_missile_type ego = get_ammo_brand(item);

    if (ego != SPMSL_NORMAL && item.is_identified())
    {
        description += "\n\n";

        string ego_key = _missile_ego_key(ego);
        string ego_desc = getEgoString(ego_key);

        description += ego_desc;
    }

    const int dam = property(item, PWPN_DAMAGE);
    const bool player_throwable = is_throwable(&you, item);
    if (player_throwable)
    {
        const int throw_delay = (10 + dam / 2);
        const int target_skill = _item_training_target(item);

        description += make_stringf(
            "\n\nBase damage: %d  Base attack delay: %.1f"
            "\nThis projectile's minimum attack delay (%.1f) "
                "is reached at skill level %d.",
            dam,
            (float) throw_delay / 10,
            (float) FASTEST_PLAYER_THROWING_SPEED / 10,
            target_skill / 10
        );

        _append_skill_needed(description, item);

        if (!is_useless_item(item) && crawl_state.need_save){
            description += _desc_attack_delay(item);

            if (property(item, PWPN_DAMAGE))
                description += "\nDamage rating: " + damage_rating(&item);
        }
    }

    if (ammo_always_destroyed(item))
        description += "\n\nIt is always destroyed on impact.";
    else if (!ammo_never_destroyed(item))
    {
        description += make_stringf(
            "\n\nIt has a 1/%d chance to be destroyed on impact.",
            ammo_destroy_chance(item)
        );
    }

    return description;
}

static string _warlock_mirror_reflect_desc()
{
    const int scaled_SH = crawl_state.need_save ? player_shield_class(100, false) : 0;
    const int SH = scaled_SH / 100;
    // We use random-rounded SH, so take a weighted average of the
    // chances with SH and SH+1.
    const int reflect_chance_numer = (100 - (scaled_SH % 100)) * SH * omnireflect_chance_denom(SH+1) + (scaled_SH % 100) * (SH+1) * omnireflect_chance_denom(SH);
    const int reflect_chance_denom = omnireflect_chance_denom(SH) * omnireflect_chance_denom(SH+1);
    const int reflect_chance = reflect_chance_numer / reflect_chance_denom;
    return "\n\nWith your current SH, it has a " + to_string(reflect_chance * 2 / 5) +
           "% chance to reflect explosive projectiles and a " + to_string(reflect_chance) +
           "% chance to reflect attacks against your willpower and other normally "
           "unblockable effects.";
}

static string _armour_ego_key(special_armour_type ego)
{
    string verbose_ego_name = lowercase_first(special_armour_type_name(ego, false));
    string terse_ego_name = lowercase_first(special_armour_type_name(ego, true));
    string ego_key = verbose_ego_name + " (" + terse_ego_name + ") armour ego";

    return ego_key;
}

/*
 * Given some name, return an armour ego type. Tries to match the description as found in
 * special_armour_type_name(), either terse or not. If `partial_matches` is set, it will fill the vector with
 * any partial matches it finds. If there is exactly one, will return this armour ego, otherwise, will fail.
 *
 * @param partial_matches   an optional pointer to a vector, in case the consumer wants to do something
 *                          with the partial match results (e.g. show them to the user). If this is `nullptr`,
 *                          will accept only exact matches.
 *
 * @return the armour ego type if successful, otherwise NUM_SPECIAL_ARMOURS if it can't find a single match.
 */
special_armour_type armour_ego_from_name(string name,
                                         vector<special_armour_type> *partial_matches)
{
    special_armour_type arm = NUM_SPECIAL_ARMOURS;

    string spec = lowercase_string(name);

    for (int i = 0; i < NUM_SPECIAL_ARMOURS; ++i)
    {
        special_armour_type sat = static_cast<special_armour_type>(i);
        const string sat_name_terse_c = special_armour_type_name(sat, true);
        const string sat_name_nonterse_c = special_armour_type_name(sat, false);
        if (sat_name_terse_c.empty() && sat_name_nonterse_c.empty())
            continue;
        const string sat_name_terse = lowercase_string(sat_name_terse_c);
        const string sat_name_nonterse = lowercase_string(sat_name_nonterse_c);

        const string full_sat_name = sat_name_nonterse + " (" + sat_name_terse + ")";
        if (spec == full_sat_name)
        {
            arm = sat;
            break;
        }

        if (partial_matches && (strstr(spec.c_str(), sat_name_terse.c_str())
                                || strstr(spec.c_str(), sat_name_nonterse.c_str())))
        {
            partial_matches->push_back(sat);
        }
    }

    // If only one matching armour ego, use that.
    if (partial_matches && arm == NUM_SPECIAL_ARMOURS && partial_matches->size() == 1)
        return (*partial_matches)[0];

    return arm;
}

static string _orb_ego_details(special_armour_type ego)
{
    switch (ego)
    {
        case SPARM_ENERGY:
            return make_stringf("\n\nSpell refund chance: %d%% (max %d%%)",
                                player_channelling_chance(), player_channelling_chance(true));

        case SPARM_GUILE:
            return make_stringf("\n\nEnemy Willpower: -%d (max -%d)",
                                guile_will_reduction(), guile_will_reduction(true));

        case SPARM_GLASS:
            return make_stringf("\n\nVitrify chance: %d%% (max %d%%)",
                        (20 + you.skill(SK_EVOCATIONS, 13)) * 100 / 1000,
                        (20 + 351) * 100 / 1000);

        case SPARM_PYROMANIA:
            return make_stringf("\n\nExplosion chance: %d%% (max %d%%)\nExplosion damage: %dd%d (max %dd%d)\n",
                                pyromania_trigger_chance(), pyromania_trigger_chance(true),
                                pyromania_damage(false, false).num, pyromania_damage(false, false).size,
                                pyromania_damage(false, true).num, pyromania_damage(false, true).size);

        case SPARM_STARDUST:
        {
            dice_def base_dam = zap_damage(ZAP_SHOOTING_STAR, stardust_orb_power(0), false, false);
            dice_def max_dam = zap_damage(ZAP_SHOOTING_STAR, stardust_orb_power(0, true), false, false);
            return make_stringf("\n\nBase shooting star damage: %dd%d (max %dd%d) + 25%% per MP spent"
                                "\nShooting stars conjured: 1 + 1 per visible enemy, up to %d (%d at max skill)",
                                    base_dam.num, base_dam.size,
                                    max_dam.num, max_dam.size,
                                    stardust_orb_max(), stardust_orb_max(true));
        }

        case SPARM_MESMERISM:
            return make_stringf("\n\nMesmerism radius: %d (max %d)", mesmerism_orb_radius(), mesmerism_orb_radius(true));

        default:
            return "";
    }
}

static string _describe_armour(const item_def &item, bool verbose, bool monster)
{
    string description;

    // orbs skip this entirely
    if (verbose && !(item.base_type == OBJ_ARMOUR && item.sub_type == ARM_ORB))
    {
        if (!monster && is_shield(item))
        {
            const int evp = -property(item, PARM_EVASION);
            const char* cumber_desc = evp < 100 ? "slightly " :
                                      evp > 100 ? "greatly " : "";
            description += make_stringf(
                "\n\nIt is cumbersome to wear, and %simpedes the evasion, "
                "spellcasting ability, and attack speed of the wearer. "
                "These penalties are reduced by the wearer's Shields skill "
                "and Strength; mastering Shields eliminates penalties.",
                cumber_desc);
        }
        if (!monster)
            description += "\n\n";
        if (is_shield(item))
        {
            description += "Base shield rating: "
                        + to_string(property(item, PARM_AC));
            description += "     Encumbrance rating: "
                        + to_string(-property(item, PARM_EVASION) / 10);
            description += "     Max blocks/turn: "
                        + to_string(shield_block_limit(item));
            if (is_unrandom_artefact(item, UNRAND_WARLOCK_MIRROR))
                description += _warlock_mirror_reflect_desc();
        }
        else
        {
            const int evp = property(item, PARM_EVASION);
            description += "Base armour rating: "
                        + to_string(property(item, PARM_AC));
            if (get_armour_slot(item) == SLOT_BODY_ARMOUR)
            {
                description += "       Encumbrance rating: "
                            + to_string(-evp / 10);
            }
            // Bardings reduce evasion by a fixed amount, and don't have any of
            // the other effects of encumbrance.
            else if (evp)
            {
                description += "       Evasion: "
                            + to_string(evp / 30);
            }
        }
    }

    const special_armour_type ego = get_armour_ego_type(item);

    const unrandart_entry *entry = nullptr;
    if (is_unrandom_artefact(item))
        entry = get_unrand_entry(item.unrand_idx);
    const bool skip_ego = is_unrandom_artefact(item)
                          && entry && (entry->flags & UNRAND_FLAG_SKIP_EGO);

    // Only give a description for armour with a known ego.
    if (ego != SPARM_NORMAL && item.is_identified() && verbose && !skip_ego)
    {
        description += "\n\n";

        string ego_prefix;
        if (is_artefact(item))
        {
            // Make this match the formatting in _randart_descrip,
            // since instead of the item being named something like
            // 'cloak of invisiblity', it's 'the cloak of the Snail (+Inv, ...)'
            string name = string(armour_ego_name(item, true)) + ": ";
            ego_prefix = make_stringf("%-*s", MAX_ARTP_NAME_LEN + 1, name.c_str());
        }
        else
            ego_prefix = "'Of " + string(armour_ego_name(item, false)) + "': ";

        string ego_key = _armour_ego_key(ego);
        string ego_desc = getEgoString(ego_key);
        if (is_artefact(item))
            ego_desc = uppercase_first(ego_desc);

        description += _format_prop_desc(ego_prefix, ego_desc);
    }

    string art_desc = _artefact_descrip(item);
    if (!art_desc.empty())
    {
        // Only add a section break if we didn't already add one before
        // printing an ego-based property.
        if (ego == SPARM_NORMAL || !verbose || skip_ego)
            description += "\n";
        description += "\n" + art_desc;
    }

    if (!monster)
    {
        if (is_enchantable_armour(item))
        {
            description += "\n\nIt can be maximally enchanted to +"
                           + to_string(armour_max_enchant(item)) + ".";
        }
        else if (armour_is_enchantable(item))
            description += "\n\nIt cannot be enchanted further.";
    }

    if (verbose
        && item.is_type(OBJ_ARMOUR, ARM_ORB)
        && item.is_identified())
    {
        description += _orb_ego_details(get_armour_ego_type(item));
    }

    // Only displayed if the player exists (not for item lookup from the menu
    // or for morgues).
    if (verbose
        && crawl_state.need_save
        && can_equip_item(item)
        && item.is_identified())
    {
        description += _equipment_property_change(item);
    }

    return description;
}

static string _describe_lignify_ac()
{
    const Form* tree_form = get_form(transformation::tree);

    // Turn into a tree, check our resulting AC, and then turn back without
    // anyone being the wiser.
    unwind_var<player_equip_set> unwind_eq(you.equipment);
    unwind_var<int8_t> unwind_talisman(you.cur_talisman, -1);
    unwind_var<transformation> unwind_form(you.form, transformation::tree);

    you.equipment.unmeld_all_equipment(true);
    you.equipment.meld_equipment(tree_form->blocked_slots, true);

    return make_stringf("If you quaff this potion your AC would be %d.",
                        you.armour_class_scaled(1));
}

static string _rarity_to_str(item_rarity_type rarity)
{
    switch (rarity)
    {
    case RARITY_VERY_RARE:
        return "very rare";
    case RARITY_RARE:
        return "rare";
    case RARITY_UNCOMMON:
        return "uncommon";
    case RARITY_COMMON:
        return "common";
    case RARITY_VERY_COMMON:
        return "very common";
    case RARITY_NONE:
        return "not found normally";
    default:
        return "buggy";
    }
}

string describe_item_rarity(const item_def &item, bool terse)
{
    item_rarity_type rarity = consumable_rarity(item);
    string desc = _rarity_to_str(rarity);

    if (terse)
        return desc;

    if (rarity == RARITY_NONE)
        return "It cannot be found normally.";
    else
    {
        return make_stringf("It is %s %s.",
                            article_a(desc).c_str(),
                            item.base_type == OBJ_POTIONS ? "potion" : "scroll");
    }
}

static string _describe_jewellery(const item_def &item, bool verbose)
{
    string description;

    description.reserve(200);

    if (verbose && !is_artefact(item) && item.is_identified())
    {
        // Explicit description of ring or amulet power.
        if (item.sub_type == AMU_REFLECTION)
        {
            description += make_stringf("\n\nIt affects your shielding (%+d).",
                                        AMU_REFLECT_SH / 2);
        }
        else if (item.plus != 0)
        {
            switch (item.sub_type)
            {
            case RING_PROTECTION:
                description += make_stringf("\n\nIt affects your AC (%+d).",
                                            item.plus);
                break;

            case RING_EVASION:
                description += make_stringf("\n\nIt affects your evasion (%+d).",
                                            item.plus);
                break;

            case RING_STRENGTH:
                description += make_stringf("\n\nIt affects your strength (%+d).",
                                            item.plus);
                break;

            case RING_INTELLIGENCE:
                description += make_stringf("\n\nIt affects your intelligence (%+d).",
                                            item.plus);
                break;

            case RING_DEXTERITY:
                description += make_stringf("\n\nIt affects your dexterity (%+d).",
                                            item.plus);
                break;

            case RING_SLAYING:
                description += make_stringf("\n\nIt affects your accuracy and"
                      " damage with ranged weapons and melee (%+d).",
                      item.plus);
                break;

            default:
                break;
            }
        }
    }

    // Artefact properties.
    string art_desc = _artefact_descrip(item);
    if (!art_desc.empty())
        description += "\n\n" + art_desc;

    if (verbose
        && crawl_state.need_save
        && item.is_identified()
        && !you.has_mutation(MUT_NO_JEWELLERY)
        && (is_artefact(item)
            || item.sub_type != RING_PROTECTION
               && item.sub_type != RING_EVASION
               && item.sub_type != AMU_REFLECTION))
    {
        description += _equipment_property_change(item);
    }

    return description;
}

static string _describe_item_curse(const item_def &item)
{
    if (!item.props.exists(CURSE_KNOWLEDGE_KEY))
        return "\nIt has a curse placed upon it.";

    const CrawlVector& curses = item.props[CURSE_KNOWLEDGE_KEY].get_vector();

    if (curses.empty())
        return "\nIt has a curse placed upon it.";

    ostringstream desc;

    desc << "\nIt bears a divine curse which improves your skill at ";
    desc << desc_curse_skills(curses) << ".";

    return desc.str();
}

static string _describe_gizmo(const item_def &item)
{
    string ret = "\n\n";

    if (item.brand)
    {
        const string name = string(gizmo_effect_name(item.brand)) + ":";
        const string fname = make_stringf("%-*s", MAX_ARTP_NAME_LEN + 1, name.c_str());
        string desc;
        switch (item.brand)
        {
            case SPGIZMO_SPELLMOTOR:
                desc = "Your spells cost less MP as you Rev up. Whenever you "
                       "cast a spell, you make a melee attack against a random "
                       "enemy in range.";
                break;

            case SPGIZMO_GADGETEER:
                desc = "Your evocable items recharge 30% faster and wands have "
                       "a 30% chance to not spend a charge.";
                break;

            case SPGIZMO_REVGUARD:
                desc = "Your AC increases as you Rev (up to +5) and while "
                       "fully Revved, your attacks may disarm enemies.";
                break;

            case SPGIZMO_AUTODAZZLE:
                desc = "It sometimes fires a blinding ray at enemies whose attacks "
                       "you dodge.";
                break;

            default:
                break;
        }

        ret += _format_prop_desc(fname, desc) + "\n";
    }

    ret += _artefact_descrip(item);

    return ret;
}

bool is_dumpable_artefact(const item_def &item)
{
    return is_artefact(item) && item.is_identified();
}

static string &_godsafe_lowercase(string &s)
{
    if (!starts_with(s, god_name(you.religion)))
        s = lowercase_first(s);
    return s;
}

static string _cannot_use_reason(const item_def &item, bool temp=true)
{
    switch (item.base_type)
    {
    case OBJ_SCROLLS: return cannot_read_item_reason(&item, temp);
    case OBJ_POTIONS: return cannot_drink_item_reason(&item, temp);
    case OBJ_BAUBLES:
    case OBJ_MISCELLANY:
    case OBJ_WANDS:   return cannot_evoke_item_reason(&item, temp);
    case OBJ_WEAPONS:
    case OBJ_STAVES:
    case OBJ_ARMOUR:
    case OBJ_JEWELLERY:
        {
            string reason;
            can_equip_item(item, temp, &reason);
            return reason;
        }
    case OBJ_TALISMANS:
        return cannot_put_on_talisman_reason(item, temp);
    default:
        // Non-equippable types (e.g. ammo) have no can_equip_item reason, but
        // can still be outright forbidden by your god.
        if (god_forbids_item(item, temp))
        {
            return make_stringf("%s forbids the use of this item.",
                                uppercase_first(god_name(you.religion)).c_str());
        }
        return "";
    }
}

static void _uselessness_desc(ostringstream &description, const item_def &item)
{
    if (!item.is_identified())
        return;
    if (is_useless_item(item, true))
    {
        description << "\n\n"; // always needed for inv descriptions
        string r;
        if (is_useless_item(item, false))
        {
            description << "This " << base_type_string(item.base_type)
                        << " is completely useless to you";
            r = _cannot_use_reason(item, false);
        }
        else
        {
            switch (item.base_type)
            {
            case OBJ_SCROLLS:
                description << "Reading this right now";
                // this is somewhat heuristic:
                if (cannot_read_item_reason().size())
                    description << " isn't possible";
                else
                    description << " will have no effect";
                break;
            case OBJ_POTIONS:
                // XX code dup
                description << "Drinking this right now";
                if (cannot_drink_item_reason().size())
                    description << " isn't possible";
                else
                    description << " will have no effect";
                break;
            case OBJ_MISCELLANY:
            case OBJ_WANDS:
                description << "You can't evoke this right now";
                break;
            default:
                description << "This " << base_type_string(item.base_type)
                            << " is useless to you right now";
                break;
            }
            r = _cannot_use_reason(item, true);
        }
        if (!r.empty())
            description << ": " << _godsafe_lowercase(r);
        else
            description << "."; // reasons always come with punctuation
    }
}

/**
 * Describe a specified item.
 *
 * @param item    The specified item.
 * @param mode    Controls various switches for the length of the description.
 * @return a string with the name, db desc, and some other data.
 */
string get_item_description(const item_def &item,
                            item_description_mode mode)
{
    ostringstream description;
    const bool verbose = mode == IDM_DEFAULT || mode == IDM_MONSTER;

#ifdef DEBUG_DIAGNOSTICS
    if (mode != IDM_MONSTER && mode != IDM_DUMP && !you.suppress_wizard)
    {
        description << setfill('0');
        description << "\n\n"
                    << "base: " << static_cast<int>(item.base_type)
                    << " sub: " << static_cast<int>(item.sub_type)
                    << " plus: " << item.plus << " plus2: " << item.plus2
                    << " special: " << item.special
                    << "\n"
                    << "quant: " << item.quantity
                    << " rnd?: " << static_cast<int>(item.rnd)
                    << " flags: " << hex << setw(8) << item.flags
                    << dec << "\n"
                    << "x: " << item.pos.x << " y: " << item.pos.y
                    << " link: " << item.link
                    << " slot: " << item.slot
                    << " ident_type: "
                    << type_is_identified(item)
                    << " value: " << item_value(item, true)
                    << "\nannotate: "
                    << stash_annotate_item(STASH_LUA_SEARCH_ANNOTATE, &item);
        if (item.props.exists(ITEM_UNIQUE_ID))
            description << "\nUID: " << item.props[ITEM_UNIQUE_ID].get_int();
    }
#endif

    if (verbose || (item.base_type != OBJ_WEAPONS
                    && item.base_type != OBJ_ARMOUR
                    && item.base_type != OBJ_BOOKS))
    {
        if (mode != IDM_MONSTER)
            description << "\n\n";

        // Would be great to support DB descriptions in monster, but maybe tricky.
        bool need_base_desc = mode != IDM_MONSTER;
        if (mode == IDM_DUMP)
        {
            description << "["
                        << item.name(DESC_DBNAME, true, false, false)
                        << "]";
            need_base_desc = false;
        }
        else if (is_unrandom_artefact(item) && item.is_identified())
        {
            const string desc = getLongDescription(get_artefact_name(item));
            if (!desc.empty())
            {
                description << desc;
                need_base_desc = false;
                description.seekp((streamoff)-1, ios_base::cur);
                description << " ";
            }
        }
        // Randart jewellery properties will be listed later,
        // just describe artefact status here.
        else if (is_artefact(item) && item.is_identified()
                 && item.base_type == OBJ_JEWELLERY)
        {
            description << "It is an ancient artefact.";
            need_base_desc = false;
        }
        else if (item.base_type == OBJ_GIZMOS)
        {
            description << "It is a fabulous contraption, custom-made by your "
                           "own hands.";
            need_base_desc = false;
        }
        else if (item.is_type(OBJ_BOOKS, BOOK_PARCHMENT)
                 && item.plus > 0 && mode == IDM_DEFAULT)
        {
            string spell_desc;
            _get_spell_description(static_cast<spell_type>(item.plus), nullptr,
                                   spell_desc);
            description << spell_desc;
            need_base_desc = false;
        }

        if (need_base_desc)
        {
            string db_name = item.name(DESC_DBNAME, true, false, false);
            string db_desc = getLongDescription(db_name);

            if (db_desc.empty())
            {
                if (item_type_removed(item.base_type, item.sub_type))
                    description << "This item has been removed.\n";
                else if (item.is_identified())
                {
                    description << "[ERROR: no desc for item name '" << db_name
                                << "']. Perhaps this item has been removed?\n";
                }
                else
                {
                    description << uppercase_first(item.name(DESC_A, true,
                                                             false, false));
                    description << ".\n";
                }
            }
            else
                description << db_desc;

            // Get rid of newline at end of description; in most cases we
            // will be adding "\n\n" immediately, and we want only one,
            // not two, blank lines. This allow allows the "unpleasant"
            // message for chunks to appear on the same line.
            description.seekp((streamoff)-1, ios_base::cur);
            description << " ";
        }
    }

    bool need_extra_line = true;
    string desc;
    switch (item.base_type)
    {
    // Weapons, armour, jewellery, books might be artefacts.
    case OBJ_WEAPONS:
        desc = _describe_weapon(item, verbose, mode == IDM_MONSTER);
        if (desc.empty())
            need_extra_line = false;
        else
            description << desc;
        if (verbose && mode != IDM_MONSTER)
            _uselessness_desc(description, item);
        break;

    case OBJ_ARMOUR:
        desc = _describe_armour(item, verbose, mode == IDM_MONSTER);
        if (desc.empty())
            need_extra_line = false;
        else
            description << desc;
        if (verbose && mode != IDM_MONSTER)
            _uselessness_desc(description, item);
        break;

    case OBJ_JEWELLERY:
        desc = _describe_jewellery(item, verbose);
        if (!desc.empty())
            description << desc;
        if (verbose && mode != IDM_MONSTER)
            _uselessness_desc(description, item);
        break;

    case OBJ_BOOKS:
        if (mode == IDM_MONSTER)
        {
            description << desc << terse_spell_list(item);
            need_extra_line = false;
        }
        else if (!verbose && is_random_artefact(item))
        {
            desc += describe_item_spells(item);
            if (desc.empty())
                need_extra_line = false;
            else
                description << desc;
        }
        break;

    case OBJ_MISSILES:
        description << _describe_ammo(item);
        if (verbose && mode != IDM_MONSTER)
            _uselessness_desc(description, item);
        break;

    case OBJ_CORPSES:
        break;

    case OBJ_STAVES:
        {
            if (verbose)
            {
                string stats = mode == IDM_MONSTER ? "" : "\n\n";
                _append_weapon_stats(stats, item);
                description << stats;
            }

            string art_desc = _artefact_descrip(item);
            if (!art_desc.empty())
                description << "\n\n" + art_desc;

            if (verbose && crawl_state.need_save && can_equip_item(item))
                description << _equipment_property_change(item);
        }
        if (verbose)
        {
            description << "\n\nIt falls into the 'Staves' category. ";
            description << _handedness_string(item);
        }
        if (verbose && mode != IDM_MONSTER)
            _uselessness_desc(description, item);
        break;

    case OBJ_MISCELLANY:
        if (item.sub_type == MISC_ZIGGURAT && you.zigs_completed)
        {
            const int zigs = you.zigs_completed;
            description << "\n\nIt is surrounded by a "
                        << (zigs >= 27 ? "blinding " : // just plain silly
                            zigs >=  9 ? "dazzling " :
                            zigs >=  3 ? "bright " :
                                         "gentle ")
                        << "glow.";
        }

        if (verbose)
        {
            _uselessness_desc(description, item);

            if (is_xp_evoker(item))
            {
                description << "\n\n";
                // slightly redundant with uselessness desc..
                const int charges = evoker_charges(item.sub_type);
                if (charges > 1)
                    description << "Charges: " << charges << ". Once all charges have been used";
                else
                    description << "Once activated";
                description << ", this device is rendered temporarily inert. "
                            << "However, it recharges as you gain experience.";

                if (evoker_plus(item.sub_type) < MAX_EVOKER_ENCHANT
                    && item.sub_type != MISC_HORN_OF_GERYON)
                {
                    description << "\n\nAdditional devices of the same type "
                            << "can be combined with it to improve the rate at "
                            << "which it recharges.";
                }
                if (!is_useless_skill(SK_EVOCATIONS)
                       && you.skill(SK_EVOCATIONS) < MAX_SKILL_LEVEL)
                {
                    description << "\n\nIncreasing your evocations skill will "
                                << "improve the rate at which it recharges.";
                }

                const string damage_str = evoke_damage_string(item);
                if (damage_str != "")
                    description << "\nDamage: " << damage_str;

                const string noise_str = evoke_noise_string(item);
                if (noise_str != "")
                    description << "\nNoise: " << noise_str;
            }
        }

        break;

    case OBJ_POTIONS:
        if (item.is_identified())
        {
            if (verbose)
            {
                if (is_useless_item(item, true))
                    _uselessness_desc(description, item);
                // anything past here is useful
                // TODO: more effect messages.
                // heal: print heal chance
                // curing: print heal chance and/or what would be cured
                else if (item.sub_type == POT_LIGNIFY)
                    description << "\n\n" + _describe_lignify_ac();
                else if (item.sub_type == POT_CANCELLATION)
                {
                    description << "\n\nIf you drink this now, you will no longer be " <<
                        describe_player_cancellation() << ".";
                }
            }
            description << "\n\n" << describe_item_rarity(item);
            need_extra_line = false;
        }
        break;

    case OBJ_WANDS:
        if (item.is_identified())
        {
            description << "\n";

            const string damage_str = evoke_damage_string(item);
            if (damage_str != "")
                description << "\nDamage: " << damage_str;

            const string noise_str = evoke_noise_string(item);
            if (noise_str != "")
                description << "\nNoise: " << noise_str;

            if (verbose)
                _uselessness_desc(description, item);
        }
        break;

    case OBJ_SCROLLS:
        if (item.is_identified())
        {
            if (verbose)
                _uselessness_desc(description, item);

            description << "\n\n" << describe_item_rarity(item);
            need_extra_line = false;
        }
        break;

    case OBJ_TALISMANS:
        if (mode != IDM_MONSTER)
            desc = _describe_talisman(item, verbose);
        if (desc.empty())
            need_extra_line = false;
        else
            description << desc;
        break;

    case OBJ_GIZMOS:
        description << _describe_gizmo(item);
        break;

    case OBJ_BAUBLES:
        if (!is_useless_item(item, false))
        {
            if (item.sub_type == BAUBLE_FLUX)
            {
                description << "\n" << _describe_talisman_form(transformation::flux);
                _append_skill_needed(desc, item, false, "   ");
                description << desc;
            }
        }
        if (verbose)
            _uselessness_desc(description, item);
        break;

    case OBJ_ORBS:
    case OBJ_GOLD:
    case OBJ_RUNES:
    case OBJ_GEMS:
    case OBJ_DETECTED:

#if TAG_MAJOR_VERSION == 34
    case OBJ_FOOD:
    case OBJ_RODS:
#endif
        // No extra processing needed for these item types.
        break;

    default:
        die("Bad item class");
    }

    if (!verbose && item.cursed())
        description << _describe_item_curse(item);
    else if (verbose && mode != IDM_MONSTER)
    {
        if (need_extra_line)
            description << "\n";
        if (item.cursed())
            description << _describe_item_curse(item);

        if (is_artefact(item))
        {
            if (item.base_type == OBJ_ARMOUR
                || item.base_type == OBJ_WEAPONS)
            {
                if (you.has_mutation(MUT_ARTEFACT_ENCHANTING))
                {
                    if (!item.is_identified())
                        description << "\nIt is an ancient artefact.";
                    else if (is_unrandom_artefact(item)
                             || (item.base_type == OBJ_ARMOUR
                                 && item.plus >= armour_max_enchant(item))
                             || (item.base_type == OBJ_WEAPONS
                                 && item.plus >= MAX_WPN_ENCHANT))
                    {
                        description << "\nEnchanting this artefact any further "
                            "is beyond even your skills.";
                    }
                }
                else
                {
                    description << "\nThis ancient artefact cannot be changed "
                        "by magic or mundane means.";
                }
            }
            // Randart jewellery has already displayed this line.
            // And gizmos really shouldn't (you just made them!)
            else if (item.base_type != OBJ_JEWELLERY && item.base_type != OBJ_GIZMOS
                     || (item.is_identified() && is_unrandom_artefact(item)))
            {
                description << "\nIt is an ancient artefact.";
            }
        }
    }

    if (verbose && origin_describable(item))
        description << "\n" << origin_desc(item) << ".";

    // This information is obscure and differs per-item, so looking it up in
    // a docs file you don't know to exist is tedious.
    if (verbose && mode != IDM_MONSTER)
    {
        description << "\n\n" << "Stash search prefixes: "
                    << userdef_annotate_item(STASH_LUA_SEARCH_ANNOTATE, &item);
        string menu_prefix = item_prefix(item, false);
        if (!menu_prefix.empty())
            description << "\nMenu/colouring prefixes: " << menu_prefix;
    }

    return description.str();
}

string get_cloud_desc(cloud_type cloud, bool include_title)
{
    if (cloud == CLOUD_NONE)
        return "";
    const string cl_name = cloud_type_name(cloud);
    const string cl_desc = getLongDescription(cl_name + " cloud");

    string ret;
    if (include_title)
        ret = "A cloud of " + cl_name + (cl_desc.empty() ? "." : ".\n\n");
    ret += cl_desc + extra_cloud_info(cloud);
    return ret;
}

typedef struct {
    string title;
    string description;
    tile_def tile;
} extra_feature_desc;

static vector<extra_feature_desc> _get_feature_extra_descs(const coord_def &pos)
{
    vector<extra_feature_desc> ret;
    const dungeon_feature_type feat = env.map_knowledge(pos).feat();

    if (you.see_cell(pos)
        && env.map_knowledge(pos).flags & MAP_AWOKEN_FOREST)
    {
        ret.push_back({
            "Awoken.",
            getLongDescription("awoken"),
            tile_def(TILE_AWOKEN_OVERLAY)
        });
    }
    if (feat_is_wall(feat) && env.map_knowledge(pos).flags & MAP_ICY)
    {
        ret.push_back({
            "A covering of ice.",
            getLongDescription("ice covered"),
            tile_def(TILE_FLOOR_ICY)
        });
    }
    else if (!feat_is_solid(feat) && you.see_cell(pos))
    {
        if (haloed(pos) && !umbraed(pos))
        {
            ret.push_back({
                "A halo.",
                getLongDescription("haloed"),
                tile_def(TILE_HALO_RANGE)
            });
        }
        if (umbraed(pos) && !haloed(pos))
        {
            ret.push_back({
                "An umbra.",
                getLongDescription("umbraed"),
                tile_def(TILE_UMBRA)
            });
        }
        if (liquefied(pos, true))
        {
            ret.push_back({
                "Liquefied ground.",
                getLongDescription("liquefied"),
                tile_def(TILE_LIQUEFACTION)
            });
        }
        if (disjunction_haloed(pos))
        {
            ret.push_back({
                "Translocational energy.",
                getLongDescription("disjunction haloed"),
                tile_def(TILE_DISJUNCT)
            });
        }
    }
    if (const auto cloud = env.map_knowledge(pos).cloudinfo())
    {
        ret.push_back({
            "A cloud of " + cloud_type_name(cloud->type) + ".",
            get_cloud_desc(cloud->type, false),
            tile_def(tileidx_cloud(*cloud)),
        });
    }
    return ret;
}

static string _feat_action_desc(const vector<command_type>& actions,
                                                dungeon_feature_type feat)
{
    static const map<command_type, string> act_str =
    {
        { CMD_GO_UPSTAIRS,      "(<)go up" },
        { CMD_GO_DOWNSTAIRS,    "(>)go down" },
        { CMD_MAP_PREV_LEVEL,   "([)view destination" },
        { CMD_MAP_NEXT_LEVEL,   "(])view destination" },
        { CMD_OPEN_DOOR,        "(O)pen" },
        { CMD_CLOSE_DOOR,       "(C)lose" },

    };
    return comma_separated_fn(begin(actions), end(actions),
        [feat] (command_type cmd)
        {
            if (cmd == CMD_GO_DOWNSTAIRS && feat_is_altar(feat))
                return string("(>)pray");
            else if (cmd == CMD_GO_DOWNSTAIRS &&
                (feat == DNGN_ENTER_SHOP
                    || feat_is_portal(feat)
                    || feat_is_gate(feat)
                    || feat == DNGN_TRANSPORTER))
            {
                // XX disable for portals without item? The command still works.
                return string("(>)enter");
            }
            else if (cmd == CMD_GO_DOWNSTAIRS && feat == DNGN_PURIFIED_MUTATION_CATALYST)
                return string("(>)imbibe");
            else if (cmd == CMD_GO_UPSTAIRS && feat_is_gate(feat))
                return string("(<)exit");
            else
                return act_str.at(cmd);
        },
        ", or ") + ".";
}

static vector<command_type> _allowed_feat_actions(const coord_def &pos)
{
    vector<command_type> actions;

    // Don't allow interacting with features while viewing other floors.
    if (!you.on_current_level)
        return actions;

    // ugh code duplication, some refactoring could be useful in all of this
    dungeon_feature_type feat = env.map_knowledge(pos).feat();
    // TODO: CMD_MAP_GOTO_TARGET
    const command_type dir = feat_stair_direction(feat);

    if (dir != CMD_NO_CMD && you.pos() == pos)
        actions.push_back(dir);

    if ((feat_is_staircase(feat) || feat_is_escape_hatch(feat))
        && !is_unknown_stair(pos)
        && feat != DNGN_EXIT_DUNGEON)
    {
        actions.push_back(dir == CMD_GO_UPSTAIRS
                            ? CMD_MAP_PREV_LEVEL : CMD_MAP_NEXT_LEVEL);
    }

    if (feat_is_door(feat) && feat != DNGN_BROKEN_DOOR && feat != DNGN_BROKEN_CLEAR_DOOR
        && (you.pos() - pos).rdist() == 1 // XX better handling of big gates
        && !feat_is_sealed(feat))
    {
        // XX maybe also a (G)o and traverse command?
        actions.push_back(feat_is_closed_door(feat)
            ? CMD_OPEN_DOOR : CMD_CLOSE_DOOR); // munge these later
    }
    return actions;
}

static string _esc_cmd_to_str(command_type cmd)
{
    string s = command_to_string(cmd);
    if (s == "<")
        return "<<";
    else
        return s;
}

void get_feature_desc(const coord_def &pos, describe_info &inf, bool include_extra)
{
    dungeon_feature_type feat = env.map_knowledge(pos).feat();

    string desc      = feature_description_at(pos, false, DESC_A);
    string desc_the  = feature_description_at(pos, false, DESC_THE);
    // remove " leading down", " leading back out of this place", etc.
    // XX maybe just dataify a short form, rather than do this awkward fixup?
    const vector<string> to_trim = {
        " leading ",
        " in the ",
        " through the ",
        " back to the ",
        " to a ",
        " to the "};
    for (const string &trim: to_trim)
        desc_the = desc_the.substr(0, desc_the.find(trim));

    string db_name   = feat == DNGN_ENTER_SHOP ? "a shop" : desc;
    strip_suffix(db_name, " (summoned)");
    string long_desc = getLongDescription(db_name);

    inf.title = uppercase_first(desc);
    if (!ends_with(desc, ".") && !ends_with(desc, "!")
        && !ends_with(desc, "?") && !desc.empty())
    {
        inf.title += ".";
    }
    // don't show "The floor." twice (maybe other things).
    if (trimmed_string(long_desc) == inf.title)
        long_desc = "";

    const string marker_desc =
        env.markers.property_at(pos, MAT_ANY, "feature_description_long");

    // suppress this if the feature changed out of view
    if (!marker_desc.empty() && env.grid(pos) == feat)
        long_desc += marker_desc;

    // Display branch descriptions on the entries to those branches.
    if (feat_is_stair(feat))
    {
        for (branch_iterator it; it; ++it)
        {
            if (it->entry_stairs == feat)
            {
                long_desc += "\n";
                long_desc += getLongDescription(it->shortname);
                break;
            }
        }
        const auto stair_dir = feat_stair_direction(feat);

        // it seems like there must be some way to refactor all this stuff so
        // it's cleaner...
        if (feat == DNGN_EXIT_DUNGEON)
        {
            // XX custom messages for other branch entrances/exits?
            long_desc += make_stringf(
                    "\nWhile standing here, you can exit the dungeon "
                    "with the <w>%s</w> key.",
                    _esc_cmd_to_str(stair_dir).c_str());
        }
        else if (feat_is_staircase(feat) || feat_is_escape_hatch(feat))
        {
            long_desc += make_stringf(
                    "\nWhile standing here, you can traverse %s "
                    "with the <w>%s</w> key.",
                    desc_the.c_str(),
                    _esc_cmd_to_str(stair_dir).c_str());

            if (is_unknown_stair(pos))
            {
                long_desc += " You have not yet explored it and cannot tell "
                             "where it leads.";
            }
            else
            {
                const command_type look_dir =
                    feat_stair_direction(feat) == CMD_GO_UPSTAIRS
                                         ? CMD_MAP_PREV_LEVEL
                                         : CMD_MAP_NEXT_LEVEL;
                long_desc +=
                    make_stringf(" You can view the location it leads to by "
                                 "examining it with <w>%s</w> and pressing "
                                 "<w>%s</w>.",
                                 command_to_string(CMD_DISPLAY_MAP).c_str(),
                                 command_to_string(look_dir).c_str());
            }
        }
        else if (feat == DNGN_ENTER_ABYSS || feat == DNGN_EXIT_THROUGH_ABYSS)
        {
            long_desc += make_stringf("\n(If you entered the Abyss now, you could be "
                                          "pulled as deep as Abyss:%d.)",
                                      abyss_default_depth(true));
        }
        else if (feat_is_portal(feat)
            || feat == DNGN_ENTER_ZIGGURAT) // augh this is technically a gate
        {
            long_desc += make_stringf(
                    "\nWhile standing here, you can %senter %s "
                    "with the <w>%s</w> key; it will vanish after you do so.",
                    feat == DNGN_ENTER_TROVE ? "try to " : "",
                    desc_the.c_str(),
                    _esc_cmd_to_str(stair_dir).c_str());
        }
        else if (feat_is_gate(feat))
        {
            // it's just special case after special case with these descs
            const string how = feat == DNGN_ENTER_HELL
                ? (stair_dir == CMD_GO_UPSTAIRS ? "to Hell" : "Hell")
                : make_stringf("through %s", desc_the.c_str());
            long_desc += make_stringf(
                    "\nWhile standing here, you can %s %s "
                    "with the <w>%s</w> key%s.",
                    stair_dir == CMD_GO_DOWNSTAIRS ? "enter" : "exit",
                    how.c_str(),
                    _esc_cmd_to_str(stair_dir).c_str(),
                    (feat == DNGN_ENTER_ZOT || feat == DNGN_EXIT_VAULTS)
                        ? " if you have enough runes" : "");
        }
    }
    else if (feat_is_altar(feat))
    {
        long_desc +=
            make_stringf("\nPray here with <w>%s</w> to learn more.\n",
                         command_to_string(CMD_GO_DOWNSTAIRS).c_str());
    }
    else if (feat == DNGN_ENTER_SHOP)
    {
        long_desc += make_stringf(
                "\nWhile standing here, you can enter <w>%s</w> with "
                "the <w>%s</w> key.",
                desc.c_str(),
                command_to_string(CMD_GO_DOWNSTAIRS).c_str());
    }
    else if (feat == DNGN_TRANSPORTER)
    {
        long_desc += make_stringf(
                "\nWhile standing here, you can enter %s with "
                "with the <w>%s</w> key.",
                desc_the.c_str(),
                command_to_string(CMD_GO_DOWNSTAIRS).c_str());
    }
    else if (feat == DNGN_PURIFIED_MUTATION_CATALYST)
    {
        if (you.religion == GOD_ZIN)
        {
            long_desc += make_stringf(
            "\nYour adherence to the laws of Zin forbids you from using "
              "such a device.");
        }
        else if (you.form == transformation::death)
        {
            long_desc += make_stringf(
            "\nYou must first come back to life before you may mutate.");
        }
        else if (you.is_lifeless_undead()
             || you.get_mutation_level(MUT_MUTATION_RESISTANCE) == 3)
        {
            long_desc += make_stringf(
            "\nThis is completely useless to you, as you cannot mutate.");
        }
        else
        {
            long_desc += make_stringf(
                      "<w>\nWhile standing here, you can crack open %s with "
                      "the</w> <cyan>%s</cyan> <w>key</w>.", desc_the.c_str(),
                       command_to_string(CMD_GO_DOWNSTAIRS).c_str());
        }
    }
    else if (feat == DNGN_SPIKE_LAUNCHER)
    {
        map_active_feature_marker* mark = env.markers.get_active_feature_at(pos, DNGN_SPIKE_LAUNCHER);
        if (mark)
        {
            dice_def dmg = zap_damage(ZAP_SPIKE_LAUNCHER, mark->power, mark->owner != MID_PLAYER, false);
            long_desc += make_stringf("\nIt does %dd%d damage.", dmg.num, dmg.size);
        }
    }
    else if (feat_is_dragon_vein(feat))
    {
        long_desc += make_stringf("\nIt inflicts %s damage when channelled.",
                        spell_damage_string(dragon_vein_to_spell(feat),
                                            false, calc_spell_power(SPELL_DRAGON_VEINS)).c_str());
    }
    else if (feat == DNGN_ICE_THORNS)
    {
        map_terrain_change_marker* mark = env.markers.get_terrain_change_at(pos, TERRAIN_CHANGE_ICE_THORNS);
        if (mark)
        {
            dice_def dmg = zap_damage(ZAP_ICE_THORNS, mark->power, mark->source_mid != MID_PLAYER, false);
            long_desc += make_stringf("\nStepping on it inflicts %dd%d damage.", dmg.num, dmg.size);
        }
    }

    // mention that trees are usually flammable
    // (except for autumnal trees in Wucad Mu's Monastery)
    if (feat_is_flammable(feat) && in_bounds(pos)
        && env.markers.property_at(pos, MAT_ANY, "veto_destroy") != "veto")
    {
        if (feat == DNGN_TREE)
            long_desc += "\n" + getLongDescription("tree burning");
        else if (feat == DNGN_MANGROVE)
            long_desc += "\n" + getLongDescription("mangrove burning");
        else if (feat == DNGN_DEMONIC_TREE)
            long_desc += "\n" + getLongDescription("demonic tree burning");
    }

    if (feat_is_door(feat) && feat != DNGN_BROKEN_DOOR && feat != DNGN_BROKEN_CLEAR_DOOR)
    {
        const bool openable = feat_is_closed_door(feat);
        const bool sealed = feat_is_sealed(feat);

        long_desc += make_stringf(
            "\nWhile adjacent to it, you can %s%s it by pressing the "
            "<w>%s</w> key.",
            sealed ? "normally " : "",
            openable ? "open" : "close",
            command_to_string(openable ? CMD_OPEN_DOOR : CMD_CLOSE_DOOR).c_str());
        if (sealed)
            long_desc += " However, this will not work until the sealing runes wear off.";
    }

    // mention that diggable walls are
    if (feat_is_diggable(feat) && in_bounds(pos)
        && env.markers.property_at(pos, MAT_ANY, "veto_destroy") != "veto")
    {
        long_desc += "\nIt can be dug through.";
    }

    // Mention things which don't stop LOS_NO_TRANS or reaching weapons,
    // but block movement.
    if (feat_is_solid(feat) && !feat_is_opaque(feat) && !feat_is_wall(feat)
        && !feat_is_closed_door(feat) && !feat_is_endless(feat))
    {
        if (feat_is_reachable_past(feat))
            long_desc += "\nA suitable weapon or spell can reach past it.";
        else
            long_desc += "\nSome spells can be cast through it.";
    }

    if (pos == you.pos() && you.on_current_level)
        long_desc += "\nYou are here.";

    inf.body << long_desc;

    if (include_extra)
    {
        const auto extra_descs = _get_feature_extra_descs(pos);
        for (const auto &d : extra_descs)
            inf.body << (d.title == extra_descs.back().title ? "" : "\n") << d.description;
    }

    inf.quote = getQuoteString(db_name);
}

static bool _do_feat_action(const coord_def &pos, const command_type action)
{
    if (action == CMD_NO_CMD)
        return true;

    switch (action)
    {
    case CMD_GO_UPSTAIRS:
    case CMD_GO_DOWNSTAIRS:
        ASSERT(pos == you.pos());
        process_command(action, crawl_state.prev_cmd);
        return false;
    case CMD_MAP_PREV_LEVEL:
    case CMD_MAP_NEXT_LEVEL:
    {
        level_pos dest = map_follow_stairs(action == CMD_MAP_PREV_LEVEL, pos);
        // XX this leaves view mode on the ui stack, any issues?
        if (dest.is_valid())
        {
            show_map(dest, true, true);
            return true;
        }
        break;
    }
    case CMD_OPEN_DOOR:
        open_door_action(pos - you.pos());
        return false;
    case CMD_CLOSE_DOOR:
        close_door_action(pos - you.pos());
        return false;
    default:
        break;
    }
    return true;
}

/*
 * @return: true if the game should stay in any outer mode (e.g. `xv`).
 */
bool describe_feature_wide(const coord_def& pos, bool do_actions)
{
    typedef struct {
        string title, body, quote;
        tile_def tile;
    } feat_info;

    vector<feat_info> feats;

    {
        describe_info inf;
        get_feature_desc(pos, inf, false);
        feat_info f = { "", "", "", tile_def(TILEG_TODO)};
        f.title = inf.title;
        f.body = trimmed_string(inf.body.str());
#ifdef USE_TILE
        tileidx_t tile = tileidx_feature(pos);
        f.tile = tile_def(tile);
#endif
        f.quote = trimmed_string(inf.quote);
        if (f.title.size() || f.body.size() || f.quote.size())
            feats.emplace_back(f);
    }
    auto extra_descs = _get_feature_extra_descs(pos);
    for (const auto &desc : extra_descs)
    {
        feat_info f = { "", "", "", tile_def(TILEG_TODO)};
        f.title = desc.title;
        f.body = trimmed_string(desc.description);
        f.tile = desc.tile;
        if (f.title.size() || f.body.size() || f.quote.size())
            feats.emplace_back(f);
    }
    if (crawl_state.game_is_hints())
    {
        string hint_text = trimmed_string(hints_describe_pos(pos.x, pos.y));
        if (!hint_text.empty())
        {
            feat_info f = { "", "", "", tile_def(TILEG_TODO)};
            f.body = hint_text;
            f.tile = tile_def(TILEG_STARTUP_HINTS);
            feats.emplace_back(f);
        }
    }
    if (feats.empty())
        return true;

    auto scroller = make_shared<Scroller>();
    auto vbox = make_shared<Box>(Widget::VERT);

    for (const auto &feat : feats)
    {
        auto title_hbox = make_shared<Box>(Widget::HORZ);
#ifdef USE_TILE
        auto icon = make_shared<Image>();
        icon->set_tile(feat.tile);
        title_hbox->add_child(std::move(icon));
#endif
        auto title = make_shared<Text>(feat.title);
        title->set_margin_for_sdl(0, 0, 0, 10);
        title_hbox->add_child(std::move(title));
        title_hbox->set_cross_alignment(Widget::CENTER);

        const bool has_desc = feat.body != feat.title && feat.body != "";

        if (has_desc || &feat != &feats.back())
        {
            title_hbox->set_margin_for_crt(0, 0, 1, 0);
            title_hbox->set_margin_for_sdl(0, 0, 20, 0);
        }
        vbox->add_child(std::move(title_hbox));

        if (has_desc)
        {
            formatted_string desc_text = formatted_string::parse_string(feat.body);
            if (!feat.quote.empty())
            {
                desc_text.cprintf("\n_________________\n\n");
                desc_text += formatted_string::parse_string("<darkgrey>" + feat.quote + "</darkgrey>");
            }
            auto text = make_shared<Text>(desc_text);
            if (&feat != &feats.back())
            {
                text->set_margin_for_sdl(0, 0, 20, 0);
                text->set_margin_for_crt(0, 0, 1, 0);
            }
            text->set_wrap_text(true);
            vbox->add_child(text);
        }
    }

    vector<command_type> actions;
    if (do_actions)
        actions = _allowed_feat_actions(pos);
    formatted_string footer_text("", CYAN);
    if (!actions.empty())
    {
        const dungeon_feature_type feat = env.map_knowledge(pos).feat();
        footer_text += formatted_string(_feat_action_desc(actions, feat));
        auto footer = make_shared<Text>();
        footer->set_text(footer_text);
        footer->set_margin_for_crt(1, 0, 0, 0);
        footer->set_margin_for_sdl(20, 0, 0, 0);
        vbox->add_child(std::move(footer));
    }

#ifdef USE_TILE_LOCAL
    vbox->max_size().width = tiles.get_crt_font()->char_width()*80;
#endif
    scroller->set_child(std::move(vbox));

    auto popup = make_shared<ui::Popup>(scroller);

    bool done = false;
    command_type action = CMD_NO_CMD;

    // use on_hotkey_event, not on_event, to preempt the scroller key handling
    popup->on_hotkey_event([&](const KeyEvent& ev) {
        int lastch = ev.key();
        action = _get_action(lastch, actions);
        done = action != CMD_NO_CMD || ui::key_exits_popup(lastch, true);
        return true;
    });

#ifdef USE_TILE_WEB
    tiles.json_open_object();
    tiles.json_open_array("feats");
    for (const auto &feat : feats)
    {
        tiles.json_open_object();
        tiles.json_write_string("title", feat.title);
        tiles.json_write_string("body", trimmed_string(feat.body));
        tiles.json_write_string("quote", trimmed_string(feat.quote));
        tiles.json_open_object("tile");
        tiles.json_write_int("t", feat.tile.tile);
        tiles.json_write_int("tex", get_tile_texture(feat.tile.tile));
        if (feat.tile.ymax != TILE_Y)
            tiles.json_write_int("ymax", feat.tile.ymax);
        tiles.json_close_object();
        tiles.json_close_object();
    }
    tiles.json_close_array();
    tiles.json_write_string("actions", footer_text.tostring());
    tiles.push_ui_layout("describe-feature-wide", 0);
    popup->on_layout_pop([](){ tiles.pop_ui_layout(); });
#endif

    ui::run_layout(std::move(popup), done);
    return _do_feat_action(pos, action);
}

void describe_feature_type(dungeon_feature_type feat)
{
    describe_info inf;
    string name = feature_description(feat, "", DESC_A, NUM_BRANCHES);
    string title = uppercase_first(name);
    if (!ends_with(title, ".") && !ends_with(title, "!") && !ends_with(title, "?"))
        title += ".";
    inf.title = title;
    inf.body << getLongDescription(name);
#ifdef USE_TILE
    const tileidx_t idx = tileidx_feature_base(feat);
    tile_def tile = tile_def(idx);
    show_description(inf, &tile);
#else
    show_description(inf);
#endif
}

void get_item_desc(const item_def &item, describe_info &inf)
{
    // Don't use verbose descriptions if the item contains spells,
    // so we can actually output these spells if space is scarce.
    const item_description_mode mode = item.has_spells() ? IDM_PLAIN
                                                         : IDM_DEFAULT;
    string name = item.name(DESC_INVENTORY_EQUIP) + ".";
    if (!in_inventory(item))
        name = uppercase_first(name);
    inf.body << name << get_item_description(item, mode);
}

static vector<command_type> _allowed_actions(const item_def& item)
{
    vector<command_type> actions;

    bool here = you.on_current_level && item.pos == you.pos();
    if (!in_inventory(item) && !here && is_travelsafe_square(item.pos))
    {
        // XX might be nice to have a way for this to be visible but grayed
        // out?
        actions.push_back(CMD_MAP_GOTO_TARGET);
        return actions;
    }

    // this is a copy, we can't do anything with it. (Probably via stash
    // search.)
    if (!valid_item_index(item.index()) && !_is_original_inventory_item(item))
        return actions;

    // XX CMD_ACTIVATE
    switch (item.base_type)
    {
    case OBJ_SCROLLS:
        if (cannot_read_item_reason(&item, true).empty())
            actions.push_back(CMD_READ);
        break;
    case OBJ_POTIONS:
        if (cannot_drink_item_reason(&item, true).empty())
            actions.push_back(CMD_QUAFF);
        break;
    default:
        break;
    }

    if (!in_inventory(item))
    {
        // guaranteed to be at the player's position
        if (!item_is_stationary(item))
            actions.push_back(CMD_PICKUP);
        return actions;
    }

    // evoking from inventory only
    if (cannot_evoke_item_reason(&item, true).empty())
        actions.push_back(CMD_EVOKE);

    if (quiver::slot_to_action(item.link)->is_valid())
        actions.push_back(CMD_QUIVER_ITEM);

    // what is this for?
    if (clua.callbooleanfn(false, "ch_item_wieldable", "i", &item))
        actions.push_back(CMD_WIELD_WEAPON);

    switch (item.base_type)
    {
    case OBJ_WEAPONS:
    case OBJ_STAVES:
        if (!item_is_equipped(item))
        {
            if (item_is_wieldable(item))
                actions.push_back(CMD_WIELD_WEAPON);
        }
        else if (item_equip_slot(item) == SLOT_WEAPON)
            actions.push_back(CMD_UNWIELD_WEAPON);
        break;
    case OBJ_ARMOUR:
        if (item_is_equipped(item))
            actions.push_back(CMD_REMOVE_ARMOUR);
        else
            actions.push_back(CMD_WEAR_ARMOUR);
        break;
    case OBJ_JEWELLERY:
    case OBJ_TALISMANS:
        if (item_is_equipped(item))
            actions.push_back(CMD_REMOVE_JEWELLERY);
        else
            actions.push_back(CMD_WEAR_JEWELLERY);
        break;
    default:
        break;
    }
    if (item_is_droppable(item))
        actions.push_back(CMD_DROP);
    actions.push_back(CMD_ADJUST_INVENTORY);
    if (!you.has_mutation(MUT_DISTRIBUTED_TRAINING)
        && _is_below_training_target(item, false))
    {
        actions.push_back(CMD_SET_SKILL_TARGET);
    }

    if (!crawl_state.game_is_tutorial())
        actions.push_back(CMD_INSCRIBE_ITEM);

    return actions;
}

static string _actions_desc(const vector<command_type>& actions)
{
    // XX code duplication
    static const map<command_type, string> act_str =
    {
        { CMD_WIELD_WEAPON, "(w)ield" },
        { CMD_UNWIELD_WEAPON, "(u)nwield" },
        { CMD_QUIVER_ITEM, "(q)uiver" }, // except for potions, see below
        { CMD_WEAR_ARMOUR, "(w)ear" },
        { CMD_REMOVE_ARMOUR, "(t)ake off" },
        { CMD_EVOKE, "e(v)oke" },
        { CMD_READ, "(r)ead" },
        { CMD_WEAR_JEWELLERY, "(p)ut on" },
        { CMD_REMOVE_JEWELLERY, "(r)emove" },
        { CMD_QUAFF, "(q)uaff" },
        { CMD_PICKUP, "(g)et" },
        { CMD_DROP, "(d)rop" },
        { CMD_INSCRIBE_ITEM, "(i)nscribe" },
        { CMD_ADJUST_INVENTORY, "(=)adjust" },
        { CMD_SET_SKILL_TARGET, "(s)kill target" },
        { CMD_MAP_GOTO_TARGET, "(g)o to location" },
    };
    bool push_quiver = false;
    return comma_separated_fn(begin(actions), end(actions),
                                [&push_quiver] (command_type cmd)
                                {
                                    if (cmd == CMD_QUAFF) // assumes quaff appears first
                                        push_quiver = true;
                                    else if (push_quiver && cmd == CMD_QUIVER_ITEM)
                                        return string("qui(v)er");
                                    return act_str.at(cmd);
                                },
                                ", or ") + ".";
}

// Take a key and a list of commands and return the command from the list
// that corresponds to the key. Note that some keys are overloaded (but with
// mutually-exclusive actions), so it's not just a simple lookup.
static command_type _get_action(int key, vector<command_type> actions)
{
    static const map<command_type, int> act_key =
    {
        { CMD_WIELD_WEAPON,     'w' },
        { CMD_UNWIELD_WEAPON,   'u' },
        { CMD_QUIVER_ITEM,      'q' }, // except for potions, see below
        { CMD_WEAR_ARMOUR,      'w' },
        { CMD_REMOVE_ARMOUR,    't' },
        { CMD_EVOKE,            'v' },
        { CMD_READ,             'r' },
        { CMD_WEAR_JEWELLERY,   'p' },
        { CMD_REMOVE_JEWELLERY, 'r' },
        { CMD_QUAFF,            'q' },
        { CMD_DROP,             'd' },
        { CMD_INSCRIBE_ITEM,    'i' },
        { CMD_PICKUP,           'g' },
        { CMD_ADJUST_INVENTORY, '=' },
        { CMD_SET_SKILL_TARGET, 's' },
        { CMD_MAP_GOTO_TARGET,  'g' },
        { CMD_GO_UPSTAIRS,      '<' },
        { CMD_GO_DOWNSTAIRS,    '>' },
        { CMD_MAP_PREV_LEVEL,   '[' },
        { CMD_MAP_NEXT_LEVEL,   ']' },
        { CMD_OPEN_DOOR,        'o' },
        { CMD_CLOSE_DOOR,       'c' },
    };

    key = tolower_safe(key);
    bool push_quiver = false;

    for (auto cmd : actions)
    {
        if (cmd == CMD_QUAFF) // quaff must come first
            push_quiver = true;
        if (push_quiver && cmd == CMD_QUIVER_ITEM && key == 'v' // ugly
            || key == act_key.at(cmd))
        {
            return cmd;
        }
    }

    return CMD_NO_CMD;
}

static level_id _item_level_id(const item_def &item)
{
    level_id loc;
    // set on stash search only
    if (!item.props.exists("level_id"))
        return loc;

    try
    {
        loc = level_id::parse_level_id(item.props["level_id"].get_string());
    }
    catch (const bad_level_id&)
    {
        // die?
    }
    return loc;
}

/**
 * Do the specified action on the specified item.
 *
 * @param item    the item to have actions done on
 * @param action  the action to do
 * @return whether to stay in the inventory menu afterwards
 */
static bool _do_action(item_def &item, const command_type action)
{
    if (action == CMD_NO_CMD)
        return true;

    unwind_bool no_more(crawl_state.show_more_prompt, false);

    // ok in principle on floor items (though I didn't enable the last two)
    switch (action)
    {
    case CMD_MAP_GOTO_TARGET:
        if (in_bounds(item.pos))
        {
            level_id loc = _item_level_id(item); // stash search handling
            if (!loc.is_valid())
                loc = level_id::current(); // may still be during an excursion
            level_pos target(loc, item.pos);
            start_translevel_travel(target);
            return false;
        }
        break;
    case CMD_PICKUP:
        ASSERT(!in_inventory(item) && valid_item_index(item.index()));
        pickup_single_item(item.index(), item.quantity);
        return false;
    case CMD_READ:             read(&item);         return false;
    case CMD_QUAFF:            drink(&item);        return false;
    case CMD_INSCRIBE_ITEM:    inscribe_item(item); return false;
    case CMD_SET_SKILL_TARGET: target_item(item);   return false;
    default:
        break;
    }

    // inv item only
    const int slot = item.link;
    ASSERT_RANGE(slot, 0, ENDOFPACK);

    switch (action)
    {
    case CMD_WIELD_WEAPON:
    case CMD_WEAR_JEWELLERY:
    case CMD_WEAR_ARMOUR:
        try_equip_item(item);
        break;

    case CMD_REMOVE_ARMOUR:
    case CMD_UNWIELD_WEAPON:
    case CMD_REMOVE_JEWELLERY:
        try_unequip_item(item);
        break;

    case CMD_QUIVER_ITEM:
        quiver::set_to_quiver(quiver::slot_to_action(slot), you.quiver_action); // ugh
        break;

    case CMD_DROP:
        // TODO: it would be better if the inscription was checked before the
        // popup closes, but that is hard
        if (!check_warning_inscriptions(you.inv[slot], OPER_DROP))
            return true;
        drop_item(slot, item.quantity);
        break;
    case CMD_ADJUST_INVENTORY: adjust_item(0, &you.inv[slot]);
        break;
    case CMD_EVOKE:
        if (!check_warning_inscriptions(you.inv[slot], OPER_EVOKE))
            return true;
        evoke_item(you.inv[slot]);
        break;
    default:
        ui::error(make_stringf("illegal inventory cmd '%d'", action));
    }
    return false;
}

void target_item(item_def &item)
{
    const skill_type skill = _item_training_skill(item);
    if (skill == SK_NONE)
        return;

    const int target = min(270, _item_training_target(item));
    if (target == 0)
        return;

    you.set_training_target(skill, target, true);
    // ensure that the skill is at least enabled
    if (you.train[skill] == TRAINING_DISABLED)
        set_training_status(skill, TRAINING_ENABLED);
    you.train_alt[skill] = you.train[skill];
    reset_training();
}

/**
 *  Display a pop-up describe any item in the game.
 *
 *  @param item       the item to be described.
 *  @param fixup_desc a function (possibly null) to modify the
 *                    description before it's displayed.
 *  @param do_actions display interaction options
 *  @return an action to perform (if any was available or selected)
 *
 */
command_type describe_item_popup(const item_def &item,
                                 function<void (string&)> fixup_desc,
                                 bool do_actions)
{
    if (!item.defined() && item.base_type != OBJ_DETECTED)
        return CMD_NO_CMD;

    // Dead players use no items.
    do_actions = do_actions && !(you.pending_revival || crawl_state.updating_scores);

    string name = item.name(DESC_INVENTORY_EQUIP) + ".";
    if (!in_inventory(item))
        name = uppercase_first(name);

    string desc = "";
    level_id loc = _item_level_id(item);
    if (loc.is_valid() && loc != level_id::current())
    {
        // should be off-level stash search only
        desc += make_stringf("It can be found on %s.\n\n",
            loc.describe(true, true).c_str());
    }

    desc += get_item_description(item);

    string quote;
    if (is_unrandom_artefact(item) && item.is_identified())
        quote = getQuoteString(get_artefact_name(item));
    else
        quote = getQuoteString(item.name(DESC_DBNAME, true, false, false));

    if (!(crawl_state.game_is_hints_tutorial()
          || quote.empty()))
    {
        desc += "\n_________________\n\n<darkgrey>" + quote + "</darkgrey>";
    }

    if (crawl_state.game_is_hints())
        desc += "\n\n" + hints_describe_item(item);

    if (fixup_desc)
        fixup_desc(desc);

    formatted_string fs_desc = formatted_string::parse_string(desc);

    const bool parchment = item.is_type(OBJ_BOOKS, BOOK_PARCHMENT);
    spellset spells = parchment ? spellset() : item_spellset(item);
    formatted_string spells_desc;
    describe_spellset(spells, &item, spells_desc, nullptr);
#ifdef USE_TILE_WEB
    string desc_without_spells = fs_desc.to_colour_string(LIGHTGRAY);
#endif
    fs_desc += spells_desc;

    vector<command_type> actions;
    if (do_actions)
        actions = _allowed_actions(item);

    const vector<pair<spell_type,char>> spell_map = map_chars_to_spells(spells);

    auto vbox = make_shared<Box>(Widget::VERT);
    auto title_hbox = make_shared<Box>(Widget::HORZ);

#ifdef USE_TILE
    vector<tile_def> item_tiles;
    get_tiles_for_item(item, item_tiles, true);
    if (item_tiles.size() > 0)
    {
        auto tiles_stack = make_shared<Stack>();
        for (const auto &tile : item_tiles)
        {
            auto icon = make_shared<Image>();
            icon->set_tile(tile);
            tiles_stack->add_child(std::move(icon));
        }
        title_hbox->add_child(std::move(tiles_stack));
    }
#endif

    auto title = make_shared<Text>(name);
    title->set_margin_for_sdl(0, 0, 0, 10);
    title_hbox->add_child(std::move(title));

    title_hbox->set_cross_alignment(Widget::CENTER);
    title_hbox->set_margin_for_crt(0, 0, 1, 0);
    title_hbox->set_margin_for_sdl(0, 0, 20, 0);
    vbox->add_child(std::move(title_hbox));

    auto scroller = make_shared<Scroller>();
    auto text = make_shared<Text>(fs_desc.trim());
    text->set_wrap_text(true);
    scroller->set_child(text);
    vbox->add_child(scroller);

    formatted_string footer_text("", CYAN);
    if (!spells.empty() || !actions.empty())
    {
        if (!spells.empty())
            footer_text.cprintf("Press a spell letter to describe it");
        if (!actions.empty())
        {
            if (!spells.empty())
                footer_text.cprintf(", or ");
            footer_text += formatted_string(_actions_desc(actions));
        }
        auto footer = make_shared<Text>();
        footer->set_text(footer_text);
        footer->set_margin_for_crt(1, 0, 0, 0);
        footer->set_margin_for_sdl(20, 0, 0, 0);
        vbox->add_child(std::move(footer));
    }

#ifdef USE_TILE_LOCAL
    vbox->max_size().width = tiles.get_crt_font()->char_width()*80;
#endif

    auto popup = make_shared<ui::Popup>(std::move(vbox));

    bool done = false;
    command_type action = CMD_NO_CMD;
    int lastch; // unused??
    bool show_spell_success = false;
    popup->on_keydown_event([&](const KeyEvent& ev) {
        const auto key = ev.key() == '{' ? 'i' : ev.key();
        lastch = key;

        action = _get_action(key, actions);
        if (action != CMD_NO_CMD || ui::key_exits_popup(key, true))
            done = true;
        else if (scroller->on_event(ev))
            return true;
        else if (key == '!'
                 && (is_equippable_item(item) || is_usable_talisman(item))
                 && item.is_identified())
        {
            string spell_success;
            // Only switch tab if there's any spell rate changes.
            if (!show_spell_success)
            {
                spell_success = _spell_fail_change_description(item, item_is_equipped(item));
                if (spell_success.empty())
                    return false;
            }

            show_spell_success = !show_spell_success;
            if (show_spell_success)
                text->set_text(formatted_string::parse_string(spell_success));
            else
                text->set_text(fs_desc.trim());
#ifdef USE_TILE_WEB
            tiles.json_open_object();
            tiles.json_write_string("body", text->get_text().to_colour_string(LIGHTGREY));
            tiles.ui_state_change("describe-spell-success", -1);
#endif
        }

        auto entry = find_if(spell_map.begin(), spell_map.end(),
                [key](const pair<spell_type,char>& e) { return e.second == key; });
        if (entry == spell_map.end())
            return false;
        describe_spell(entry->first, nullptr, &item);
        done = already_learning_spell();
        return true;
    });

#ifdef USE_TILE_WEB
    tiles.json_open_object();
    tiles.json_write_string("title", name);
    desc_without_spells += "SPELLSET_PLACEHOLDER";
    trim_string(desc_without_spells);
    tiles.json_write_string("body", desc_without_spells);
    write_spellset(spells, &item, nullptr);

    tiles.json_write_string("actions", footer_text.tostring());
    tiles.json_open_array("tiles");
    for (const auto &tile : item_tiles)
    {
        tiles.json_open_object();
        tiles.json_write_int("t", tile.tile);
        tiles.json_write_int("tex", get_tile_texture(tile.tile));
        if (tile.ymax != TILE_Y)
            tiles.json_write_int("ymax", tile.ymax);
        tiles.json_close_object();
    }
    tiles.json_close_array();
    tiles.push_ui_layout("describe-item", 0);
    popup->on_layout_pop([](){ tiles.pop_ui_layout(); });
#endif

    ui::run_layout(std::move(popup), done);

    return action;
}

/**
 *  Describe any item in the game and offer interactions if available.
 *
 *  This is split out from the popup because _do_action is necessarily non
 *  const but we would like to offer the description UI for items not in
 *  inventory in places where only a const item_def is available.
 *
 *  @param item       the item to be described.
 *  @param fixup_desc a function (possibly null) to modify the
 *                    description before it's displayed.
 *  @return whether to remain in the outer mode (inventory, `xv`) after the popup.
 *
 */
bool describe_item(item_def &item, function<void (string&)> fixup_desc, bool do_actions)
{
    command_type action = describe_item_popup(item, fixup_desc, do_actions);
    return _do_action(item, action);
}

void inscribe_item(item_def &item)
{
    mprf_nocap(MSGCH_EQUIPMENT, "%s", item.name(DESC_INVENTORY).c_str());

    const bool is_inscribed = !item.inscription.empty();
    string prompt = is_inscribed ? "Replace inscription with what? "
                                 : "Inscribe with what? ";

    char buf[79];
    int ret = msgwin_get_line(prompt, buf, sizeof buf, nullptr,
                              item.inscription);
    if (ret)
    {
        canned_msg(MSG_OK);
        return;
    }

    string new_inscrip = buf;
    trim_string_right(new_inscrip);

    if (item.inscription == new_inscrip)
    {
        canned_msg(MSG_OK);
        return;
    }

    item.inscription = new_inscrip;

    mprf_nocap(MSGCH_EQUIPMENT, "%s", item.name(DESC_INVENTORY).c_str());
    you.wield_change  = true;
    quiver::set_needs_redraw();
}

static bool _divine_casting()
{
    return you.divine_exegesis || you.chaos_eisegesis;
}

/**
 * List the simple calculated stats of a given spell, when cast by the player
 * in their current condition.
 *
 * @param spell     The spell in question.
 */
static string _player_spell_stats(const spell_type spell)
{
    string description;
    description += make_stringf("\nLevel: %d", spell_difficulty(spell));

    const string schools = spell_schools_string(spell);
    description +=
        make_stringf("        School%s: %s",
                     schools.find("/") != string::npos ? "s" : "",
                     schools.c_str());

    if (!crawl_state.need_save
        || (get_spell_flags(spell) & spflag::monster))
    {
        description += "\n";
        return description; // all other info is player-dependent
    }


    string failure;
    if (_divine_casting())
        failure = "0%";
    else if (spell_can_be_enkindled(spell) && you.has_mutation(MUT_MNEMOPHAGE)
             && !you.duration[DUR_ENKINDLED])
    {
        failure = make_stringf("%d%% <darkgrey>(%d%%)</darkgrey>",
                                    failure_rate_to_int(raw_spell_fail(spell)),
                                    failure_rate_to_int(raw_spell_fail(spell, true)));
    }
    else
        failure = failure_rate_to_string(raw_spell_fail(spell));
    description += make_stringf("        Fail: %s", failure.c_str());

    const pair<string, string> effect = effect_description(spell);
    const string damage_string = spell_damage_string(spell);
    const int acc = spell_acc(spell);
    const string defence_string = spell_defence_string(spell);
    const string resist_string = spell_resist_string(spell);
    // TODO: generalize this pattern? It's very common in descriptions
    int padding = (acc != -1 || !defence_string.empty()) ? 8
                   : damage_string.size() ? 6 : 5;
    padding = max(padding, static_cast<int>(effect.first.size()));
    description += make_stringf("\n\n%*s: ", padding, "Power");
    description += spell_power_string(spell);

    if (!effect.first.empty())
    {
        description += make_stringf("\n%*s: %s", padding, effect.first.c_str(),
                                    effect.second.c_str());

        const string max_effect = spell_max_effect_string(spell);
        if (!max_effect.empty())
            description += " (max power: " + max_effect + ")";
    }
    if (damage_string != "")
    {
        description += make_stringf("\n%*s: ", padding, "Damage");
        description += damage_string;

        const string max_dam = spell_max_damage_string(spell);
        if (!max_dam.empty())
            description += " (max " + max_dam + ")";
    }
    if (acc != -1)
    {
        ostringstream acc_str;
        _print_bar(acc, 3, "", acc_str);
        description += make_stringf("\n%*s: %s", padding, "Accuracy",
                                                    acc_str.str().c_str());
    }

    const string range_str = spell_range_string(spell);
    if (!range_str.empty())
    {
        description += make_stringf("\n%*s: %s", padding, "Range",
                                    range_str.c_str());
    }
    description += make_stringf("\n%*s: ", padding, "Noise");
    description += spell_noise_string(spell);
    if (!defence_string.empty())
    {
        description += make_stringf("\n%*s: %s", padding, "Defences",
                                    defence_string.c_str());
    }
    if (!resist_string.empty())
    {
        description += make_stringf("\n%*s: %s", padding, "Resists",
                                    resist_string.c_str());
    }
    description += "\n";
    return description;
}

static string _get_skill_training_change(skill_type skill,
                                         string *spell_fail_details)
{
    unwind_var<uint8_t> unwind_skill(you.skills[skill]);
    unwind_var<unsigned int> unwind_sp(you.skill_points[skill]);

    const int cur_ac = you.armour_class_scaled(100);
    const int cur_ev = you.evasion_scaled(100, false);
    const int cur_sh = player_displayed_shield_class(100, false);
    const FixedVector<int, MAX_KNOWN_SPELLS> cur_fail = _spell_fail_rates();

    const int scaled_cur_skill = you.skill(skill, 10, true);
    const bool mastering = scaled_cur_skill >= 26 * 10;
    const char* msg = mastering ? "mastering" : "training 1 level of";

    preview_skill_level(skill, scaled_cur_skill + 10);

    const int new_ac = you.armour_class_scaled(100);
    const int new_ev = you.evasion_scaled(100, false);
    const int new_sh = player_displayed_shield_class(100, false);
    const FixedVector<int, MAX_KNOWN_SPELLS> new_fail = _spell_fail_rates();

    const float ac_diff = (float)(new_ac - cur_ac) / 100.0;
    const float ev_diff = (float)(new_ev - cur_ev) / 100.0;
    const float sh_diff = (float)(new_sh - cur_sh) / 100.0;

    int fail_change, visible_fail_change;
    _largest_spell_fail_change(cur_fail, new_fail, fail_change,
                               visible_fail_change);

    if (spell_fail_details)
    {
        *spell_fail_details = _spell_fail_change_list(cur_fail, new_fail,
                                  mastering ? "If you mastered this skill"
                                            : "If you trained 1 level of this skill");
    }

    string description;
    if (skill == SK_ARMOUR)
    {
        description = make_stringf("\nWith your current stats and equipment, %s "
                                   "this skill would increase your AC by %.1f and "
                                   "your EV by %.1f.",
                                   msg, ac_diff, ev_diff);
    }
    else if (skill == SK_DODGING)
    {
        description = make_stringf("\nWith your current stats and equipment, %s "
                                   "this skill would increase your EV by %.1f.",
                                   msg, ev_diff);
    }
    else if (skill == SK_SHIELDS)
    {
        description = make_stringf("\nWith your current stats and equipment, %s "
                                   "this skill would increase your SH by %.1f.",
                                   msg, sh_diff);
    }

    if (fail_change != 0)
    {
        if (description.empty())
        {
            description = make_stringf("\nWith your current stats and "
                                       "equipment, %s this skill would", msg);
        }
        else
            description += "\nIt would also";
        description += (fail_change > 0) ? " worsen" : " improve";
        description += " your spell failure";
        if (visible_fail_change == 0)
            description += " trivially.";
        else
        {
            description += make_stringf(" by up to %d%%%s.",
                                        abs(visible_fail_change),
                                        spell_fail_details
                                        && !spell_fail_details->empty()
                                        ? " (press '!' for details)" : "");
        }
    }

    return description;
}

string get_skill_description(skill_type skill, bool need_title,
                             string *spell_fail_details)
{
    string lookup = skill_name(skill);
    string result = "";

    if (need_title)
    {
        result = lookup;
        result += "\n\n";
    }

    result += getLongDescription(lookup);

    const int target = you.get_training_target(skill);
    if (target > 0 && target <= 270 && target > you.skill(skill, 10, false, false))
    {
        result +=  make_stringf("\nYour current training target is %.1f.",
                                target / 10.0);

        _append_skill_target_desc(result, skill, target, 0);

        result += "\n";
    }

    const int base_target = you.get_training_target(skill, true);
    if (base_target > 0 && base_target <= 270
        && base_target > you.skill(skill, 10, true))
    {
        result += make_stringf("\nYour current base training target is %.1f.",
                               base_target / 10.0);

        _append_skill_target_desc(result, skill, base_target, 0, true);

        result += "\n";
    }

    if (you.skills[skill] < MAX_SKILL_LEVEL && !is_useless_skill(skill))
        result += _get_skill_training_change(skill, spell_fail_details);
    if (skill == SK_INVOCATIONS)
    {
        if (you.has_mutation(MUT_FORLORN))
        {
            result += "\n";
            result += "How on earth did you manage to pick this up?";
        }
        else if (invo_skill(you.religion) != SK_INVOCATIONS)
        {
            result += "\n";
            result += uppercase_first(apostrophise(god_name(you.religion)))
                      + " powers are not affected by the Invocations skill.";
        }
    }
    else if (skill == invo_skill(you.religion))
    {
        result += "\n";
        result += uppercase_first(apostrophise(god_name(you.religion)))
                  + " powers are based on " + skill_name(skill) + " instead"
                    " of Invocations skill.";
    }

    if (is_forbidden_skill(skill))
    {
        result += "\n";
        result += uppercase_first(god_name(you.religion))
                  + " forbids the training of this skill.";
    }

    return result;
}

/// How much ench_power do we think a monster casts this spell with, given a
/// certain spellpower?
static int _mon_hex_pow(const spell_type spell, const monster_info* mi, bool is_wand)
{
    int pow = is_wand ? mons_wand_power(mi->hd, spell)
                      : mons_spellpower(*mi, spell);

    // Adjust by any power multipliers which may exist in zap definition.
    const zap_type ztype = spell_to_zap(spell);
    if (ztype != NUM_ZAPS)
        pow = zap_ench_power(ztype, pow, true);

    return pow;
}

/**
 * What are the odds of the given spell, cast by a monster with the given
 * spell_hd, affecting the player?
 */
int hex_chance(const spell_type spell, const monster_info* mi, bool is_wand)
{
    const int pow = _mon_hex_pow(spell, mi, is_wand);
    const int will = apply_willpower_bypass(*mi, you.willpower());
    const int chance = hex_success_chance(will, pow, 100, true);
    if (spell == SPELL_STRIP_WILLPOWER)
        return chance + (100 - chance) / 3; // ignores wl 1/3rd of the time
    return chance;
}

/**
 * Describe miscast effects from a spell
 *
 * @param spell
 */
static string _miscast_damage_string(spell_type spell)
{
    const map <spschool, string> damage_flavor = {
        { spschool::conjuration, "irresistible" },
        { spschool::necromancy, "draining" },
        { spschool::fire, "fire" },
        { spschool::ice, "cold" },
        { spschool::air, "electric" },
        { spschool::earth, "fragmentation" },
    };

    const map <spschool, string> special_flavor = {
        { spschool::summoning, "summons a nameless horror" },
        { spschool::translocation, "anchors you in place" },
        { spschool::hexes, "slows you" },
        { spschool::alchemy, "poisons you" },
        { spschool::forgecraft, "corrodes you" },
    };

    spschools_type disciplines = get_spell_disciplines(spell);
    vector <string> descs;

    for (const auto &flav : special_flavor)
        if (disciplines & flav.first)
            descs.push_back(flav.second);

    int dam = max_miscast_damage(spell);
    vector <string> dam_flavors;
    for (const auto &flav : damage_flavor)
        if (disciplines & flav.first)
            dam_flavors.push_back(flav.second);

    if (!dam_flavors.empty())
    {
        descs.push_back(make_stringf("deals up to %d %s damage", dam,
                                     comma_separated_line(dam_flavors.begin(),
                                                         dam_flavors.end(),
                                                         " or ").c_str()));
    }

    return (descs.size() > 1 ? "either " : "")
         + comma_separated_line(descs.begin(), descs.end(), " or ", "; ");
}

static int _spell_fail_at_level(spell_type spell, const skill_set &skills,
                                int level, int *skill_xp = nullptr)
{
    unwind_var<FixedVector<uint8_t, NUM_SKILLS>> unwind_skills(you.skills);
    unwind_var<FixedVector<unsigned int, NUM_SKILLS>>
        unwind_sp(you.skill_points);

    // Model training the skills.
    // For normal-skilling species, we add up the skill point cost of training
    // all skills. For djinni and gnolls, we instead find the max skill points
    // to raise any of them to the desired level, assuming in the case of
    // djinni that they train only magic skills and multiply by the number of
    // skills trained. Neither takes into account the effect of raising
    // skills not asked for, like spellcasting or armour.
    int total_skill_points = 0;
    int max_skill_points = 0;
    for (skill_type sk : skills)
    {
        // Some skills might not be able to reach the level because of
        // reductions, in which case cap them.
        const int target = min(level, max_modified_skill_level(sk));
        if (you.skill(sk, 10, false, false) >= target)
            continue;

        int sp_for_skill = skill_points_for_level(sk, target);
        int sp_needed = sp_for_skill - you.skill_points[sk];

        total_skill_points += sp_needed;
        max_skill_points = max(max_skill_points, sp_needed);

        you.skill_points[sk] = sp_for_skill;
        you.skills[sk] = calc_skill_level_change(sk, you.skills[sk],
                                                 you.skill_points[sk]);
    }

    if (skill_xp)
    {
        // XXX: this will be a bit high if some skills reach max part way
        // through training all skills by max_skill_points
        if (you.has_mutation(MUT_DISTRIBUTED_TRAINING))
            total_skill_points = max_skill_points * gnoll_total_skill_cost();
        else if (you.has_mutation(MUT_INNATE_CASTER))
            total_skill_points = max_skill_points * djinni_magic_skill_cost();

        *skill_xp = skill_experience_for_skill_points(total_skill_points);
    }

    return failure_rate_to_int(raw_spell_fail(spell, false, false));
}

static string _spell_fail_training_desc(spell_type spell)
{
    const int target_fail = 10;
    if (!you_can_memorise(spell)
        || failure_rate_to_int(raw_spell_fail(spell, false, false)) <= target_fail)
    {
        return "";
    }

    skill_set skills;
    spell_skills(spell, skills);
    if (skills.empty())
        return "";

    const int max_level = MAX_SKILL_LEVEL * 10;
    if (_spell_fail_at_level(spell, skills, max_level) > target_fail)
    {
        return make_stringf("You cannot reach a failure rate of %d%% for "
                            "this spell by training only its schools.\n",
                            target_fail);
    }

    // Search for the lowest level that reaches the target.
    int lo = 0;
    int hi = max_level;
    while (lo < hi)
    {
        const int mid = (lo + hi) / 2;
        if (_spell_fail_at_level(spell, skills, mid) <= target_fail)
            hi = mid;
        else
            lo = mid + 1;
    }
    const int level = hi;

    int experience;
    _spell_fail_at_level(spell, skills, level, &experience);

    skill_set to_train;
    for (skill_type sk : skills)
        if (you.skill(sk, 10, false, false) < min(level, max_modified_skill_level(sk)))
            to_train.insert(sk);

    string desc = make_stringf("With your current stats and equipment, "
                               "training %s to %d.%d would reduce your "
                               "failure rate to %d%%.",
                               skill_names(to_train).c_str(),
                               level / 10, level % 10, target_fail);
    desc += make_stringf(" This would take %s.", _xl_cost_desc(experience).c_str());
    return desc + "\n";
}

/**
 * Describe mostly non-numeric player-specific information about a spell.
 *
 * (E.g., your god's opinion of it, whether it's in a high-level book that
 * you can't memorise from, whether it's currently useless for whatever
 * reason...)
 *
 * @param spell     The spell in question.
 */
static string _player_spell_desc(spell_type spell)
{
    if (!crawl_state.need_save || (get_spell_flags(spell) & spflag::monster)
        || !is_player_book_spell(spell))
    {
        return ""; // all info is player-dependent
    }

    ostringstream description;

    if (!_divine_casting())
    {
        description << "Miscasting this spell causes magic contamination"
                    << (fail_severity(spell) ?
                        " and also " + _miscast_damage_string(spell) : "")
                    << ".\n";

        description << _spell_fail_training_desc(spell);
    }

    if (spell == SPELL_BATTLESPHERE)
    {
        vector<spell_type> battlesphere_spells = player_battlesphere_spells();
        description << "Your battlesphere";
        if (battlesphere_spells.empty())
            description << " is not activated by any of your spells";
        else
        {
            description << " fires when you cast "
                        << comma_separated_fn(battlesphere_spells.begin(),
                                              battlesphere_spells.end(),
                                              spell_title,
                                              " or ");
        }
        description << ".\n";
    }

    if (spell == SPELL_SPELLSPARK_SERVITOR)
    {
        spell_type servitor_spell = player_servitor_spell();
        description << "Your servitor";
        if (servitor_spell == SPELL_NO_SPELL)
            description << " is unable to mimic any of your spells";
        else
            description << " casts " << spell_title(player_servitor_spell());
        description << ".\n";
    }
    else if (spell == SPELL_PLATINUM_PARAGON)
    {
        if (you.props.exists(PARAGON_WEAPON_KEY))
        {
            description << "Your paragon wields "
                        << you.props[PARAGON_WEAPON_KEY].get_item()
                           .name(DESC_A, true).c_str()
                        << ".\n";
        }
    }
    else if (you.has_spell(SPELL_SPELLSPARK_SERVITOR) && spell_servitorable(spell))
    {
        if (failure_rate_to_int(raw_spell_fail(spell)) <= 20)
            description << "Your servitor can be imbued with this spell.\n";
        else
        {
            description << "Your servitor could be imbued with this spell if "
                           "your spell success rate were higher.\n";
        }
    }

    if (spell == SPELL_IRRADIATE)
        description << "This inflicts up to 40% magical contamination when cast by you.\n";

    // Report summon cap
    const int limit = summons_limit(spell, true);
    if (limit)
    {
        description << "You can sustain at most " + number_in_words(limit)
                    // Attempt to clarify that flayed ghosts are NOT included in the cap
                    << (spell == SPELL_MARTYRS_KNELL ? " martyred shade" : " creature")
                    << (limit > 1 ? "s" : "")
                    << " summoned by this spell.\n";
    }

    if (god_likes_spell(spell, you.religion))
    {
        description << uppercase_first(god_name(you.religion))
                    << " supports the use of this spell.\n";
    }

    if (you.has_mutation(MUT_MNEMOPHAGE) && spell_can_be_enkindled(spell)
        && !_divine_casting())
    {
        description << "This spell is empowered while you are enkindled.\n";
    }

    if (!you_can_memorise(spell))
    {
        description << "\nYou cannot "
                    << (you.has_spell(spell) ? "cast" : "memorise")
                    << " this spell: "
                    << desc_cannot_memorise_reason(spell)
                    << "\n";
    }
    else if (casting_is_useless(spell, true))
    {
        // this preempts the more general uselessness call below, for the sake
        // of applying slightly different formatting.
        description << "\n<red>"
                    << uppercase_first(casting_uselessness_reason(spell, true))
                    << "</red>\n";
    }
    else if (spell_is_useless(spell, true, false))
    {
        description << "\nThis spell would have no effect right now because "
                    << spell_uselessness_reason(spell, true, false)
                    << "\n";
    }

    if (spell == SPELL_GRAVE_CLAW && you.has_spell(SPELL_GRAVE_CLAW))
    {
        description << "\nYou have harvested enough death to cast this spell "
                    << you.props[GRAVE_CLAW_CHARGES_KEY].get_int() << " time"
                    << (you.props[GRAVE_CLAW_CHARGES_KEY].get_int() == 1 ? "" : "s")
                    << ". (Maximum of " << GRAVE_CLAW_MAX_CHARGES << ".)";
    }

    return description.str();
}


/**
 * Describe a spell, as cast by the player.
 *
 * @param spell     The spell in question.
 * @return          Information about the spell; does not include the title or
 *                  db description, but does include level, range, etc.
 */
string player_spell_desc(spell_type spell)
{
    return _player_spell_stats(spell) + _player_spell_desc(spell);
}

/**
 * Examine a given spell. Set the given string to its description, stats, &c.
 * If it's a book in a spell that the player is holding, mention the option to
 * memorise it.
 *
 * @param spell         The spell in question.
 * @param mon_owner     If this spell is being examined from a monster's
 *                      description, 'spell' is that monster. Else, null.
 * @param description   Set to the description & details of the spell.
 */
static void _get_spell_description(const spell_type spell,
                                   const monster_info *mon_owner,
                                   string &description)
{
    description.reserve(500);

    const string long_descrip = getLongDescription(string(spell_title(spell))
                                                   + " spell");

    if (!long_descrip.empty())
        description += long_descrip;
    else
    {
        description += "This spell has no description. "
                       "Casting it may therefore be unwise. "
#ifdef DEBUG
                       "Instead, go fix it. ";
#else
                       "Please file a bug report.";
#endif
    }

    if (mon_owner)
    {
        if (spell == SPELL_CONJURE_LIVING_SPELLS)
        {
            const spell_type living_spell = living_spell_type_for(mon_owner->type);
            description += make_stringf("\n%s creates living %s spells.\n",
                                        uppercase_first(mon_owner->full_name(DESC_A)).c_str(),
                                        spell_title(living_spell));
        }
        else if (spell == SPELL_QUICKSILVER_BOLT)
        {
            if (player_is_debuffable())
            {
                description += make_stringf("\nIf you are struck by this,"
                                            " you will no longer be %s.\n",
                                            describe_player_cancellation(true).c_str());
            }
            else
                description += "\nYou currently have no enchantments that could be"
                               " removed by this.\n";

        }

        const int mon_pow = mons_spellpower(*mon_owner, spell);
        const int range = calc_spell_range(spell, mon_pow, mon_owner->is(MB_PLAYER_SERVITOR));
        const int minrange = (spell == SPELL_CALL_DOWN_LIGHTNING
                                || spell == SPELL_FLASHING_BALESTRA
                                || spell == SPELL_BECKONING_GALE ? 3 : 0);

        const string rangestr = range_string(range, -1, minrange);
        if (!rangestr.empty())
        {
            description += "\nRange : ";
            description += rangestr;
        }

        const string defence_string = spell_defence_string(spell, true, mon_pow);
        const string resist_string = spell_resist_string(spell, true, mon_pow);
        if (!defence_string.empty())
            description += "\nDefences : " + defence_string;
        if (!resist_string.empty())
            description += "\nResists : " + resist_string;

        if (crawl_state.need_save && you_worship(GOD_DITHMENOS))
        {
            if (!valid_marionette_spell(spell))
            {
                description += "\n\n<magenta>This spell cannot be performed via "
                               "Aphotic Marionette.</magenta>\n";
            }
            else if (spell_has_marionette_override(spell))
            {
                description += "\n\n<magenta>When cast via Aphotic Marionette, "
                               "this spell will affect the player instead.";
            }
        }

        description += "\n";

        // Report summon cap
        const int limit = summons_limit(spell, false);
        if (limit)
        {
            description += make_stringf("%s can sustain at most %s creature%s "
                               "summoned by this spell.\n",
                               uppercase_first(mon_owner->full_name(DESC_THE)).c_str(),
                               number_in_words(limit).c_str(),
                               limit > 1 ? "s" : "");
        }

        // only display this if the player exists (not in the main menu)
        if (crawl_state.need_save && (get_spell_flags(spell) & spflag::WL_check)
#ifndef DEBUG_DIAGNOSTICS
            && mon_owner->attitude != ATT_FRIENDLY
#endif
            )
        {
            // XXX: This is slightly wrong in the very unlikely case the monster
            //      has a wand and *also* natively knows the spell inside that
            //      wand. But it's quite a bit of refactoring for something that
            //      will almost never happen.
            const bool is_wand = mon_owner->get_wand_spell() == spell;
            string wiz_info;
#ifdef WIZARD
            if (you.wizard)
                wiz_info += make_stringf(" (pow %d)", _mon_hex_pow(spell, mon_owner, is_wand));
#endif
            description += you.immune_to_hex(spell)
                ? make_stringf("You cannot be affected by this "
                               "spell right now. %s\n",
                               wiz_info.c_str())
                : make_stringf("Chance to defeat your Will: %d%%%s\n",
                               hex_chance(spell, mon_owner, is_wand),
                               wiz_info.c_str());
        }

    }
    else
        description += player_spell_desc(spell);

    const string quote = getQuoteString(string(spell_title(spell)) + " spell");
    if (!quote.empty())
        description += "_________________\n\n<darkgrey>" + quote + "</darkgrey>";
}

/**
 * Provide the text description of a given spell.
 *
 * @param spell     The spell in question.
 * @param inf[out]  The spell's description is concatenated onto the end of
 *                  inf.body.
 */
#ifdef USE_TILE_LOCAL
void get_spell_desc(const spell_type spell, describe_info &inf)
{
    string desc;
    _get_spell_description(spell, nullptr, desc);
    inf.body << desc;
}
#endif

/**
 * Examine a given spell. List its description and details, and handle
 * memorising the spell in question, if the player is able & chooses to do so.
 *
 * @param spelled   The spell in question.
 * @param mon_owner If this spell is being examined from a monster's
 *                  description, 'mon_owner' is that monster. Else, null.
 */
void describe_spell(spell_type spell, const monster_info *mon_owner,
                    const item_def* item)
{
    UNUSED(item);

    string desc;
    _get_spell_description(spell, mon_owner, desc);

    auto vbox = make_shared<Box>(Widget::VERT);
#ifdef USE_TILE_LOCAL
    vbox->max_size().width = tiles.get_crt_font()->char_width()*80;
#endif

    auto title_hbox = make_shared<Box>(Widget::HORZ);
#ifdef USE_TILE
    auto spell_icon = make_shared<Image>();
    spell_icon->set_tile(tile_def(tileidx_spell(spell)));
    title_hbox->add_child(std::move(spell_icon));
#endif

    string spl_title = spell_title(spell);
    trim_string(desc);

    auto title = make_shared<Text>();
    title->set_text(spl_title);
    title->set_margin_for_sdl(0, 0, 0, 10);
    title_hbox->add_child(std::move(title));

    title_hbox->set_cross_alignment(Widget::CENTER);
    title_hbox->set_margin_for_crt(0, 0, 1, 0);
    title_hbox->set_margin_for_sdl(0, 0, 20, 0);
    vbox->add_child(std::move(title_hbox));

    auto scroller = make_shared<Scroller>();
    auto text = make_shared<Text>();
    text->set_text(formatted_string::parse_string(desc));
    text->set_wrap_text(true);
    scroller->set_child(std::move(text));
    vbox->add_child(scroller);

    auto popup = make_shared<ui::Popup>(std::move(vbox));

    bool done = false;
    int lastch;
    popup->on_keydown_event([&](const KeyEvent& ev) {
        lastch = ev.key();
        done = ui::key_exits_popup(lastch, true);
        if (scroller->on_event(ev))
            return true;
        return done;
    });

#ifdef USE_TILE_WEB
    tiles.json_open_object();
    auto tile = tile_def(tileidx_spell(spell));
    tiles.json_open_object("tile");
    tiles.json_write_int("t", tile.tile);
    tiles.json_write_int("tex", get_tile_texture(tile.tile));
    if (tile.ymax != TILE_Y)
        tiles.json_write_int("ymax", tile.ymax);
    tiles.json_close_object();
    tiles.json_write_string("title", spl_title);
    tiles.json_write_string("desc", desc);
    tiles.push_ui_layout("describe-spell", 0);
    popup->on_layout_pop([](){ tiles.pop_ui_layout(); });
#endif

    ui::run_layout(std::move(popup), done);
}

/**
 * Examine a given ability. List its description and details.
 *
 * @param ability   The ability in question.
 */
void describe_ability(ability_type ability)
{
    describe_info inf;
    inf.title = ability_name(ability);
    inf.body << get_ability_desc(ability, false);
    tile_def tile = tile_def(tileidx_ability(ability));
    show_description(inf, &tile);
}

/**
 * Examine a given deck.
 */
void describe_deck(deck_type deck)
{
    describe_info inf;

    if (deck == DECK_STACK)
        inf.title = "A stacked deck";
    else
        inf.title = "The " + deck_name(deck);

    inf.body << deck_description(deck);

    show_description(inf);
}

/**
 * Describe a given mutation. List its description and details.
 */
void describe_mutation(mutation_type mut)
{
    describe_info inf;
    // TODO: mutation_name was not designed for use as a title, sometimes has
    // the wrong casing, is often cryptic
    inf.title = uppercase_first(mutation_name(mut)).c_str();

    const bool has_mutation = you.has_mutation(mut);
    if (has_mutation && mutation_max_levels(mut) > 1)
    {
        inf.title += make_stringf(" (level %d/%d)",
                                  you.get_mutation_level(mut),
                                  mutation_max_levels(mut));
    }
    inf.body << get_mutation_desc(mut);

    const tileidx_t base_tile_idx = get_mutation_tile(mut);
    if (base_tile_idx)
    {
        const int offset = (has_mutation
                            ? you.get_mutation_level(mut, false)
                            : mutation_max_levels(mut))
                           - 1;
        const tile_def tile = tile_def(base_tile_idx + offset);
        show_description(inf, &tile);
    }
    else
        show_description(inf);
}

string bane_long_description(bane_type bane, bool ignore_player)
{
    const bool player_has = !ignore_player && you.banes[bane];
    ostringstream output;

    const string key = make_stringf("%s bane", bane_name(bane, true).c_str());
    string lookup = getLongDescription(key);

    if (!lookup.empty())
    {
        hint_replace_cmds(lookup);
        output << lookup;
    }
    else
        output << bane_desc(bane) << "\n";

    if (bane == BANE_DILETTANTE && player_has)
    {
        CrawlVector& vec = you.props[DILETTANTE_SKILL_KEY].get_vector();
        output   << "\nYour " << skill_name(static_cast<skill_type>(vec[0].get_int()))
                 << ", " << skill_name(static_cast<skill_type>(vec[1].get_int()))
                 << ", and " << skill_name(static_cast<skill_type>(vec[2].get_int()))
                 << " are currently affected.\n";
    }

    const int dur = bane_base_duration(bane);
    string dur_str;
    if (dur > BANE_DUR_LONG)
        dur_str = "very long";
    else if (dur > BANE_DUR_MEDIUM)
        dur_str = "long";
    else if (dur > BANE_DUR_SHORT)
        dur_str = "moderate length of";
    else
        dur_str = "short length of";

    output << make_stringf("\nThis bane usually lasts a %s time.\n", dur_str.c_str());

    if (player_has)
    {
        int needed_xl = xl_to_remove_bane(bane);
        string desc = make_stringf("\n<lightmagenta>"
                                   "This bane will be lifted from you when you "
                                   "gain another %.1f XLs worth of experience."
                                   "</lightmagenta>",
                                    (float)needed_xl / 10.0f);
        output << desc;
    }

    return output.str();
}

void describe_bane(bane_type bane)
{
    describe_info inf;
    inf.title = uppercase_first(bane_name(bane));
    inf.body << bane_long_description(bane);

    show_description(inf);
}

void describe_weapon_ego(brand_type wpn)
{
    describe_info inf;
    string ego_key = _weapon_ego_key(wpn);
    string ego_desc = getEgoString(ego_key);

    inf.title = uppercase_first(ego_key);
    inf.body << ego_desc;

    show_description(inf);
}

void describe_armour_ego(special_armour_type arm)
{
    describe_info inf;
    string ego_key = _armour_ego_key(arm);
    string ego_desc = getEgoString(ego_key);

    inf.title = uppercase_first(ego_key);
    inf.body << ego_desc;

    show_description(inf);
}

void describe_missile_ego(special_missile_type msl)
{
    describe_info inf;
    string ego_key = _missile_ego_key(msl);
    string ego_desc = getEgoString(ego_key);

    inf.title = uppercase_first(ego_key);
    inf.body << ego_desc;

    show_description(inf);
}

static string _describe_draconian(const monster_info& mi)
{
    string description;
    const int subsp = mi.draconian_subspecies();

    if (subsp != mi.type)
    {
        description += "It has ";

        switch (subsp)
        {
        case MONS_BLACK_DRACONIAN:      description += "black ";   break;
        case MONS_YELLOW_DRACONIAN:     description += "yellow ";  break;
        case MONS_GREEN_DRACONIAN:      description += "green ";   break;
        case MONS_PURPLE_DRACONIAN:     description += "purple ";  break;
        case MONS_RED_DRACONIAN:        description += "red ";     break;
        case MONS_WHITE_DRACONIAN:      description += "white ";   break;
        case MONS_GREY_DRACONIAN:       description += "grey ";    break;
        case MONS_PALE_DRACONIAN:       description += "pale ";    break;
        default:
            break;
        }

        description += "scales. ";
    }

    switch (subsp)
    {
    case MONS_BLACK_DRACONIAN:
        description += "Sparks flare out of its mouth and nostrils.";
        break;
    case MONS_YELLOW_DRACONIAN:
        description += "Acidic fumes swirl around it.";
        break;
    case MONS_GREEN_DRACONIAN:
        description += "Venom drips from its jaws and stinger tail.";
        break;
    case MONS_PURPLE_DRACONIAN:
        description += "Its outline shimmers with magical energy.";
        break;
    case MONS_RED_DRACONIAN:
        description += "Smoke pours from its nostrils.";
        break;
    case MONS_WHITE_DRACONIAN:
        description += "Frost pours from its nostrils.";
        break;
    case MONS_GREY_DRACONIAN:
        description += "Its scales and tail are adapted to the water.";
        break;
    case MONS_PALE_DRACONIAN:
        description += "It is cloaked in a pall of superheated steam.";
        break;
    default:
        break;
    }

    return description;
}

static const char* _get_resist_name(mon_resist_flags res_type)
{
    switch (res_type)
    {
    case MR_RES_ELEC:
        return "electricity";
    case MR_RES_POISON:
        return "poison";
    case MR_RES_FIRE:
        return "fire";
    case MR_RES_STEAM:
        return "steam";
    case MR_RES_COLD:
        return "cold";
    case MR_RES_CORR:
        return "acid and corrosion";
    case MR_RES_MIASMA:
        return "miasma";
    case MR_RES_NEG:
        return "negative energy";
    case MR_RES_DAMNATION:
        return "damnation";
    case MR_RES_TORMENT:
        return "torment";
    default:
        return "buggy resistance";
    }
}

static const char* _get_threat_desc(mon_threat_level_type threat)
{
    switch (threat)
    {
    case MTHRT_UNDEF: // ?
    case MTHRT_TRIVIAL: return "Minor";
    case MTHRT_EASY:    return "Low";
    case MTHRT_TOUGH:   return "High";
    case MTHRT_NASTY:   return "Lethal";
    default:            return "Eggstreme";
    }
}

static string _flavour_base_desc(attack_flavour flavour)
{
    static const map<attack_flavour, string> base_descs = {
        { AF_ACID,              "acid damage"},
        { AF_BLINK,             "blink self" },
        { AF_BLINK_WITH,        "blink together with the defender" },
        { AF_COLD,              "cold damage" },
        { AF_CONFUSE,           "cause confusion" },
        { AF_DRAIN,             "drain life" },
        { AF_VAMPIRIC,          "drain health from the living" },
        { AF_DRAIN_SPEED,       "drain speed" },
        { AF_ANTIMAGIC,         "drain magic" },
        { AF_SCARAB,            "drain speed and health" },
        { AF_ELEC,              "electric damage" },
        { AF_FIRE,              "fire damage" },
        { AF_SEAR,              "remove fire resistance" },
        { AF_MINIPARA,          "poison and momentary paralysis" },
        { AF_POISON_PARALYSE,   "poison and paralysis/slowing" },
        { AF_POISON,            "poison" },
        { AF_POISON_STRONG,     "strong poison" },
        { AF_DISTORT,           "distortion" },
        { AF_RAGE,              "drive defenders berserk" },
        { AF_CHAOTIC,           "chaos" },
        { AF_STEAL,             "steal items" },
        { AF_CONSTRICT,         "begin ongoing constriction" },
        { AF_HOLY,              "extra damage to undead/demons" },
        { AF_PAIN,              "extra pain damage to the living" },
        { AF_ENSNARE,           "ensnare with webbing" },
        { AF_FLOOD,             "flood the defender's lungs" },
        { AF_PURE_FIRE,         "" },
        { AF_VULN,              "reduce willpower" },
        { AF_SHADOWSTAB,        "increased damage when unseen" },
        { AF_DROWN,             "drowning damage" },
        { AF_CONTAM_WATER,      "spread contamination & shallow water" },
        { AF_CORRODE,           "cause corrosion" },
        { AF_TRAMPLE,           "knock back the defender" },
        { AF_WEAKNESS,          "cause weakness" },
        { AF_BARBS,             "embed barbs" },
        { AF_SPIDER,            "summon a spider" },
        { AF_BLOODZERK,         "become enraged on drawing blood" },
        { AF_SLEEP,             "induce sleep" },
        { AF_SWOOP,             "swoops behind the defender beforehand" },
        { AF_FLANK,             "slips behind the defender beforehand" },
        { AF_DRAG,              "drag the defender backwards"},
        { AF_FOUL_FLAME,        "extra damage, especially to the good" },
        { AF_HELL_HUNT,         "summon demonic beasts" },
        { AF_SWARM,             "summon more of itself" },
        { AF_ALEMBIC,           "vent poison clouds" },
        { AF_BOMBLET,           "deploy bomblets" },
        { AF_AIRSTRIKE,         "open air damage" },
        { AF_TRICKSTER,         "drain, daze, or confuse" },
        { AF_UGLY_THING,        "random ugly thing damage" },
        { AF_DOOM,              "inflict doom" },
        { AF_SLIMIFY,           "slowly slimify the target" },
        { AF_DIM,               "diminish the target's spells" },
        { AF_BURSTSHROOM,       "grow burstshrooms behind the defender" },
        { AF_PLAIN,             "" },
    };

    const string* desc = map_find(base_descs, flavour);

    // Don't crash on missing descriptions.
    if (!desc)
        return "undefined";

    return *desc;
}

struct mon_attack_info
{
    mon_attack_def definition;
    const item_def* weapon;
    bool operator < (const mon_attack_info &other) const
    {
        return std::tie(definition.type, definition.flavour,
                        definition.damage, weapon)
             < std::tie(other.definition.type, other.definition.flavour,
                        other.definition.damage, other.weapon);
    }
};

/**
 * What weapon is the given monster using for the given attack, if any?
 *
 * @param mi        The monster in question.
 * @param atk       The attack number. (E.g. 0, 1, 2...)
 * @return          The melee weapon being used by the monster for the given
 *                  attack, if any.
 */
static const item_def* _weapon_for_attack(const monster_info& mi, int atk)
{
    // XXX: duplicates monster::weapon()
    if (mi.type == MONS_DRAUGR && atk > 0)
        return nullptr;
    if ((atk % 2) && mi.wields_two_weapons())
    {
        item_def *alt_weap = mi.inv[MSLOT_ALT_WEAPON].get();
        if (alt_weap && is_weapon(*alt_weap))
            return alt_weap;
    }
    item_def* weapon = mi.inv[MSLOT_WEAPON].get();
    if (weapon && is_weapon(*weapon))
        return weapon;
    return nullptr;
}

static mon_attack_info _atk_info(const monster_info& mi, int i)
{
    const mon_attack_def &attack = mi.attack[i];
    const item_def* weapon = nullptr;
    // XXX: duplicates monster::weapon()
    if (attack.type == AT_HIT || attack.type == AT_WEAP_ONLY)
        weapon = _weapon_for_attack(mi, i);
    mon_attack_info attack_info = { attack, weapon };
    return attack_info;
}

// Return a string describing the maximum damage from a monster's weapon brand
static string _brand_damage_string(const monster_info &mi, brand_type brand,
                                   int dam, int wpn_base_dmg = 0)
{
    const char * name = brand_type_name(brand, true);
    int brand_dam;
    // Only include damaging brands
    // Heavy is included in base damage calculations instead
    switch (brand)
    {
        case SPWPN_FLAMING:
        case SPWPN_FREEZING:
        case SPWPN_DRAINING:
            brand_dam = dam / 2;
            break;
        case SPWPN_CONCUSSION:
            brand_dam = dam * 3 / 4;
            break;
        case SPWPN_ELECTROCUTION:
            brand_dam = 20;
            break;
        case SPWPN_DISTORTION:
            brand_dam = 26;
            break;
        case SPWPN_HOLY_WRATH:
            // Hopefully this isn't too confusing for non-holy-vuln players
            brand_dam = dam * 15 / 10;
            break;
        case SPWPN_FOUL_FLAME:
            brand_dam = dam * 0.75;
            break;
        case SPWPN_PAIN:
            brand_dam = mi.has_necromancy_spell() ? mi.hd * 2 : mi.hd / 2;
            break;
        case SPWPN_VALOUR:
        {
            const dice_def dmg = zap_damage(ZAP_VALOUR_BEAM, wpn_base_dmg, true, false);
            brand_dam = dmg.num * dmg.size;
            break;
        }
        case SPWPN_ENTANGLING:
            brand_dam = 4;
            break;
        case SPWPN_SUNDERING:
            return make_stringf(" + %d per 4 attacks", dam * 3 / 2);
        case SPWPN_VENOM:
        case SPWPN_ANTIMAGIC:
        case SPWPN_CHAOS:
            return make_stringf(" + %s", name);
        default:
            return "";
    }

    return make_stringf(" + %d (%s)", brand_dam, name);
}

// Describe the damage from a monster's magical staff
static string _monster_staff_damage_string(const monster_info &mi,
                                           stave_type staff)
{
    // From monster::skill
    const int evo_skill = mi.hd;
    int staff_skill;
    if (staff == STAFF_NECROMANCY)
        staff_skill = mi.has_necromancy_spell() ? mi.hd : mi.hd / 2;
    else
        staff_skill = mi.is_actual_spellcaster() ? mi.hd : mi.hd / 3;

    string dam_type_string = _staff_damage_type_string(staff);

    return make_stringf(" + %d (%s)",
                        _staff_max_damage(staff, staff_skill, evo_skill),
                        dam_type_string.c_str());
}

struct mon_attack_desc_info
{
    map<mon_attack_info, int> attack_counts;
    brand_type special_flavour;
    bool needs_range_desc;
    bool has_any_bonus;
    bool flavour_without_dam;
    bool plural;
    size_t attk_desc_width;
    size_t damage_width;
    size_t range_width;
    size_t bonus_width;
    vector<string> attack_descriptions;
    vector<string> damage_descriptions;
    vector<string> range_descriptions;
    vector<string> bonus_descriptions;
};

static void _check_attack_counts_and_flavours(const monster_info &mi,
                                              mon_attack_desc_info &di)
{
    for (int i = 0; i < MAX_NUM_ATTACKS; i++)
    {
        mon_attack_info attack_info = _atk_info(mi, i);
        const mon_attack_def &attack = attack_info.definition;
        if (attack.type == AT_NONE)
            break; // assumes there are no gaps in attack arrays

        // Multi-headed monsters must always have their multi-attack in the
        // first slot (unless they're draugr, where the weapon hit is always
        // first).
        if (mi.has_hydra_multi_attack()
             && i == (mi.type == MONS_DRAUGR ? 1 : 0))
        {
            // XXX: Subtract the copies of this attack that will be found in
            //      remaining attack slots.
            di.attack_counts[attack_info] =
                mi.num_heads - (mi.type == MONS_DRAUGR ? 2 : 3);
        }
        else
            ++di.attack_counts[attack_info];

        if (i > 0)
            di.plural = true;

        const item_def *quiv = mi.inv[MSLOT_MISSILE].get();
        if (quiv && quiv->base_type == OBJ_MISSILES)
        {
            di.plural = true;
            if (quiv->sub_type == MI_DART || quiv->sub_type == MI_THROWING_NET)
            {
                di.has_any_bonus = true;
                di.flavour_without_dam = true;
            }
        }

        // Nessos' special cased poisonous ranged attacks
        if (mi.type == MONS_NESSOS && attack_info.weapon && is_range_weapon(*attack_info.weapon))
        {
            di.has_any_bonus = true;
            di.flavour_without_dam = true;
        }

        if (attack.reach > 1 || attack.cleaves
            || (attack_info.weapon && (weapon_reach(*attack_info.weapon) > 1)))
        {
            di.needs_range_desc = true;
        }

        if (attack.flavour == AF_PLAIN || attack.flavour == AF_PURE_FIRE)
            continue;

        di.has_any_bonus = true;
        const bool needs_dam = !flavour_triggers_damageless(attack.flavour)
                                && !flavour_has_mobility(attack.flavour);
        if (!needs_dam)
            di.flavour_without_dam = true;
    }
}

static void _add_attack_flavour_desc(string& desc, attack_flavour flavour,
                                     const mon_attack_def &attack,
                                     mon_attack_desc_info &di, int flav_dam, int real_dam,
                                     int attk_mult)
{
    if (!desc.empty())
        desc += " + ";

    desc += uppercase_first(_flavour_base_desc(flavour));
    if (flav_dam && attack.flavour != AF_PURE_FIRE)
    {
        const string dmg_desc = make_stringf(" (max %d%s)",
                                             flav_dam,
                                             attk_mult > 1 ? " each" : "");

        // XXX: If we need to do much more of this, use a more general solution.
        if (attack.flavour == AF_MINIPARA || attack.flavour == AF_POISON_PARALYSE)
            desc.insert(desc.find("poison") + 7, dmg_desc);
        else
            desc += dmg_desc;
    }
    else if (flavour == AF_DRAIN)
        desc += make_stringf(" (max %d damage)", real_dam / 2);
    else if (flavour == AF_CONSTRICT)
    {
        desc += make_stringf(" (%d-%d dam)", attack.damage,
                                attack.damage*2);
    }

    if (di.flavour_without_dam
        && !desc.empty()
        && !flavour_triggers_damageless(attack.flavour)
        && !flavour_has_mobility(attack.flavour))
    {
        desc += " (if damage dealt)";
    }
}

// Get all the info required to form one row of the table of attacks.
static void _attacks_table_row(const monster_info &mi, mon_attack_desc_info &di,
                               const mon_attack_info &info, const item_def* wpn)
{
    const mon_attack_def &attack = info.definition;
    const bool ranged = wpn && is_range_weapon(*wpn);

    int attk_mult = di.attack_counts[info];
    di.attack_counts[info] = 0;

    // Part 1: The "Attacks" column
    // Display the name of the attack, along with any weapon used with it

    if (weapon_multihits(wpn))
        attk_mult *= weapon_hits_per_swing(*wpn);
    string attk_name = uppercase_first(mon_attack_name_short(attack.type));
    if (ranged)
        attk_name = "Shoot";
    string weapon_descriptor = "";
    if (wpn)
        weapon_descriptor = ": " + wpn->name(DESC_PLAIN, true, true, false);
    else if (di.special_flavour != SPWPN_NORMAL)
        weapon_descriptor = ": " + ghost_brand_name(di.special_flavour, mi.type);
    string attk_desc = make_stringf("%s%s", attk_name.c_str(),
                                    weapon_descriptor.c_str());
    if (attk_mult > 1)
    {
        attk_desc = make_stringf("%dx %s%s", attk_mult, attk_name.c_str(),
                                    weapon_descriptor.c_str());
    }
    di.attack_descriptions.emplace_back(attk_desc);
    di.attk_desc_width = max(di.attk_desc_width, attk_desc.length());

    // Part 2: The "Max Damage" column
    // Display the max damage from the attack (including any weapon)
    // and additionally display max brand damage separately

    int flav_dam = flavour_damage(attack.flavour, mi.hd, false);

    int dam = attack.damage;
    int slaying = mi.slaying();

    if (attack.flavour == AF_PURE_FIRE)
        dam = flav_dam;
    else if (attack.flavour == AF_CONSTRICT)
        dam = 0;
    else if (attack.flavour == AF_PAIN)
        flav_dam = (mi.props.exists(NECROMANCER_KEY)) ? mi.hd * 2 : mi.hd / 2;
    else if (wpn)
    {
        // From attack::calc_damage
        // damage = 1 + random2(monster attack damage)
        //          + random2(weapon damage) + random2(1 + enchant + slay)
        // (HACK?: Bake in the athame debuff roll into the max display.)
        int base_dam = (wpn->sub_type == WPN_ATHAME) ? property(*wpn, PWPN_DAMAGE) + 4:
                                                       property(*wpn, PWPN_DAMAGE);
        dam += brand_adjust_weapon_damage(base_dam, get_weapon_brand(*wpn), false) - 1;
        if (ranged && mons_class_flag(mi.type, M_ARCHER))
            dam += archer_bonus_damage(mi.hd);
        slaying += wpn->plus;
    }
    dam += max(slaying, 0);

    // Show damage modified by effects, if applicable
    int real_dam = dam;
    if (!ranged)
    {
        if (mi.is(MB_STRONG) || mi.is(MB_BERSERK) || mi.is(MB_FRENZIED))
            real_dam = real_dam * 3 / 2;
        if (mi.is(MB_TEMPERED))
            real_dam = real_dam * 5 / 4;
        if (mi.is(MB_IDEALISED))
            real_dam = real_dam * 2;
        if (mi.is(MB_WEAK))
            real_dam = real_dam * 2 / 3;
    }
    if (mi.is(MB_TOUCH_OF_BEOGH))
        real_dam = real_dam * 4 / 3;
    if (mi.is(MB_FIGMENT))
        real_dam = real_dam * 2 / 3;

    string dam_str;
    if (dam != real_dam)
        dam_str = make_stringf("%d (base %d)", real_dam, dam);
    else
        dam_str = make_stringf("%d", dam);

    if (attack.flavour == AF_PURE_FIRE)
        dam_str += " fire";

    string brand_str;
    if (wpn)
    {
        if (wpn->base_type == OBJ_WEAPONS)
        {
            brand_str = _brand_damage_string(mi, get_weapon_brand(*wpn),
                                             real_dam, property(*wpn, PWPN_DAMAGE));
        }
        else if (wpn->base_type == OBJ_STAVES)
        {
            brand_str = _monster_staff_damage_string(mi,
                            static_cast<stave_type>(wpn->sub_type));
        }
    }
    else if (di.special_flavour != SPWPN_NORMAL)
        brand_str = _brand_damage_string(mi, di.special_flavour, real_dam);

    string final_dam_str = make_stringf("%s%s%s", dam_str.c_str(),
                                        brand_str.c_str(),
                                        attk_mult > 1 ? " each" : "");
    di.damage_descriptions.emplace_back(final_dam_str);
    di.damage_width = max(di.damage_width, final_dam_str.size());

    // Part 3: The "Range" column
    string range_desc = "";

    int reach = attack.reach;
    if (wpn)
        reach += weapon_reach(*wpn) - 1;

    if (reach > 1)
        range_desc += to_string(reach);
    if (attack.cleaves)
    {
        if (reach > 1)
            range_desc += " ";
        range_desc += "(Cleave)";
    }

    di.range_descriptions.emplace_back(range_desc);
    di.range_width = max(di.range_width, range_desc.size());

    // Part 4: The "Bonus" column
    // Describe any additional effects from a monster's attack flavour

    string bonus_desc = "";
    // Attack flavours don't apply to ranged weapon attacks...
    if (!ranged)
    {
        _add_attack_flavour_desc(bonus_desc, attack.flavour, attack, di, flav_dam, real_dam, attk_mult);

        if (mi.is(MB_FIRE_CHAMPION))
        {
            _add_attack_flavour_desc(bonus_desc, AF_FIRE, attack, di,
                                     flavour_damage(AF_FIRE, mi.hd, false), real_dam, attk_mult);
            di.has_any_bonus = true;
        }

        if (mi.is(MB_CHAOS_LACE))
        {
            _add_attack_flavour_desc(bonus_desc, AF_CHAOTIC, attack, di, 0, real_dam, attk_mult);
            di.flavour_without_dam = !di.has_any_bonus;
            di.has_any_bonus = true;
        }
    }
    // ...except Nessos' ranged attacks apply venom as a special effect
    else if (mi.type == MONS_NESSOS)
        bonus_desc += make_stringf("Poison");

    di.bonus_descriptions.emplace_back(bonus_desc);
    di.bonus_width = max(di.bonus_width, bonus_desc.size());
}

// Get all the info required to form an attacks table row for the monster's
// throwing weapons, if applicable.
static void _attacks_table_row_throwing(const monster_info &mi,
                                        mon_attack_desc_info &di)
{
    item_def *quiv = mi.inv[MSLOT_MISSILE].get();
    if (!quiv || quiv->base_type != OBJ_MISSILES)
        return;

    string throw_str = "Throw: ";
    if (quiv->is_type(OBJ_MISSILES, MI_THROWING_NET))
        throw_str += quiv->name(DESC_A, false, false, true, false);
    else
        throw_str += pluralise(quiv->name(DESC_PLAIN, false, false,
                                          true, false));
    di.attack_descriptions.emplace_back(throw_str);
    di.attk_desc_width = max(di.attk_desc_width, throw_str.size());

    string dam_desc = "0";
    string bonus_desc = "";
    if (quiv->sub_type == MI_THROWING_NET)
        bonus_desc = "Ensnare in a net";
    else if (quiv->sub_type == MI_DART)
    {
        switch (quiv->brand)
        {
        case SPMSL_CURARE:
            dam_desc = "12 (curare)"; // direct curare damage is 2d6
            bonus_desc = "Poison and slowing";
            break;
        case SPMSL_POISONED:
            bonus_desc = "Poison";
            break;
        case SPMSL_BLINDING:
            bonus_desc = "Blinding and confusion";
            break;
        case SPMSL_FRENZY:
            bonus_desc = "Drive defenders into a frenzy";
            break;
        case SPMSL_DISPERSAL:
            bonus_desc = "Blink the defender away";
            break;
        case SPMSL_DISJUNCTION:
            bonus_desc = "Blink the defender repeatedly";
        default:
            break;
        }
    }
    else // ordinary missiles
    {
        // Missile attacks use the damage number of a monster's first attack
        const mon_attack_info info = _atk_info(mi, 0);
        const mon_attack_def &attack = info.definition;
        int dam = attack.damage;
        dam += property(*quiv, PWPN_DAMAGE) - 1;
        dam += max(mi.slaying(), 0);
        if (mons_class_flag(mi.type, M_ARCHER))
            dam += archer_bonus_damage(mi.hd);
        string silver_str;
        if (quiv->brand == SPMSL_SILVER)
        {
            string dmg_msg;
            int silver_dam = max(dam / 3,
                                 silver_damages_victim(&you, dam, dmg_msg));
            silver_str = make_stringf(" + %d (silver)", silver_dam);
        }
        dam_desc = make_stringf("%d%s", dam, silver_str.c_str());
    }

    di.damage_descriptions.emplace_back(dam_desc);
    di.bonus_descriptions.emplace_back(bonus_desc);
    di.damage_width = max(di.damage_width, dam_desc.size());
    di.bonus_width = max(di.bonus_width, bonus_desc.size());

    di.range_descriptions.emplace_back(to_string(LOS_RADIUS));
    di.needs_range_desc = true;
    di.range_width = 5;
}

// Build the table of attacks, for real
static void _build_table_of_attacks(mon_attack_desc_info &di,
                                    ostringstream &result)
{
    // Hopefully enough width for every possibility
    di.damage_width    = min(di.damage_width, (size_t) 31);
    di.bonus_width     = min(di.bonus_width, 69 - di.damage_width - di.range_width);

    // Table lines can't be longer than 80 chars wide (incl 4 spaces)
    // so cut off the attack description if it's too long.
    // Note: minimum 7 (length of "Attacks")
    di.attk_desc_width = min(di.attk_desc_width,
                             76 - di.damage_width - di.range_width - di.bonus_width);

    // Now we can actually build the table of attacks
    // Note: columns are separated by (a minimum of) 2 spaces

    // First, the table header
    result << padded_str(di.plural ? "Attacks" : "Attack",
                         di.attk_desc_width + 2)
           << padded_str("Max Damage", di.damage_width + 2);
    if (di.needs_range_desc)
        result << padded_str("Range", di.range_width + 2);
    if (di.has_any_bonus)
    {
        result << padded_str(di.flavour_without_dam ? "Bonus"
                                                    : "After Damaging Hits",
                             di.bonus_width);
    }
    result << "\n";

    // Table body
    for (unsigned int i = 0; i < di.attack_descriptions.size(); ++i)
    {
        result << chop_string(di.attack_descriptions[i], di.attk_desc_width)
               << "  "
               << chop_string(di.damage_descriptions[i], di.damage_width)
               << "  ";

        if (di.needs_range_desc)
        {
            result << chop_string(di.range_descriptions[i].empty() ? "1"
                                    : di.range_descriptions[i], di.range_width) << "  ";
        }

        result << chop_string(di.bonus_descriptions[i], di.bonus_width)
               << "\n";
    }
}

// Get a description of the monster's to-hit, the player's to-hit against
// the monster, and a table of attacks, for the monster description.
static string _monster_attacks_description(const monster_info& mi)
{
    // Spectral weapons use the wielder's stats to attack, so displaying
    // their 'monster' damage here is just misleading.
    // TODO: display the right number without an awful hack
    if (mi.type == MONS_SPECTRAL_WEAPON)
        return "";

    ostringstream result;
    mon_attack_desc_info di;
    di.special_flavour = SPWPN_NORMAL;

    if (mi.props.exists(SPECIAL_WEAPON_KEY))
    {
        ASSERT(mi.type == MONS_PANDEMONIUM_LORD || mons_is_pghost(mi.type));
        di.special_flavour = (brand_type) mi.props[SPECIAL_WEAPON_KEY].get_int();
    }

    di.has_any_bonus = false;
    di.needs_range_desc = false;
    di.flavour_without_dam = false;
    di.plural = false;

    _check_attack_counts_and_flavours(mi, di);

    if (di.attack_counts.empty())
        return "";

    _describe_mons_to_hit(mi, result);

    result << "\n";

    // Assign minimum column widths according to the lengths of their headers.
    di.attk_desc_width = di.plural ? 7 : 6;         // "Attack"/"Attacks"
    di.damage_width   = 10;                         // "Max Damage"
    di.range_width = di.needs_range_desc ? 5 : 0;   // "Range"
    di.bonus_width = !di.has_any_bonus      ? 0     // no bonus column
                   : di.flavour_without_dam ? 5     // "Bonus"
                                            : 19;   // "After Damaging Hits"

    // Get the info for the table of attacks
    for (int i = 0; i < MAX_NUM_ATTACKS; ++i)
    {
        const mon_attack_info info = _atk_info(mi, i);
        if (!di.attack_counts[info])
            continue;

        _attacks_table_row(mi, di, info, info.weapon);

        // For ranged weapons, it's misleading to show attack flavours on the
        // same table row as the ranged weapon damage, since monsters
        // (except Nessos) don't apply their attack flavour to ranged attacks.

        // So that the player can see the attack flavour of the monster's
        // primary melee attack at all times, when the monster has a ranged
        // weapon, we add an extra row for the melee base damage and flavour of
        // the monster's corresponding melee attack.
        if (info.weapon && is_range_weapon(*info.weapon))
            _attacks_table_row(mi, di, info, nullptr);
    }

    // Check for throwing weapons
    _attacks_table_row_throwing(mi, di);

    // Use all the gathered information in `di` to build the table
    _build_table_of_attacks(di, result);

    result << "\n";

    return result.str();
}

#define SPELL_LIST_BEGIN "[SPELL_LIST_BEGIN]"
#define SPELL_LIST_END "[SPELL_LIST_END]"

static string _monster_spells_description(const monster_info& mi, bool mark_spells)
{
    // Show monster spells and spell-like abilities.
    if (!mi.has_spells())
        return "";

    formatted_string description;

    // hacky, refactor so this isn't necessary
    if (mark_spells)
        description += SPELL_LIST_BEGIN;
    describe_spellset(monster_spellset(mi), nullptr, description, &mi);
    if (mark_spells)
        description += SPELL_LIST_END;

    description.cprintf("\nTo read a description, press the key listed above. "
        "(AdB) indicates damage (the sum of A B-sided dice), "
        "(x%%) indicates the chance to defeat your Will, "
        "and (y) indicates the spell range");
    description.cprintf(crawl_state.need_save
        ? "; shown in red if you are in range.\n"
        : ".\n");

    return description.to_colour_string();
}

static string _monster_notice_chance(const monster_info& mi)
{
    ostringstream result;

    result << uppercase_first(mi.pronoun(PRONOUN_SUBJECTIVE)) << " "
           << conjugate_verb("have", mi.pronoun_plurality())
           << " a ";

    int perception = mi.perception() * 100;
    int stealth = player_stealth() * 100;

    if (stealth < perception)
        result << 100;
    else
        result << perception * 100 / stealth;

    result << "% chance to notice you each turn.\n";

    return result.str();
}

static void _describe_aux_hit_chance(ostringstream &result, vector<string>& auxes, int chance)
{
    result << " and " << chance << "% to hit with your ";
    for (size_t i = 0; i < auxes.size(); ++i)
    {
        if (i > 0 && auxes.size() > 2)
        {
            if (i < auxes.size() - 1)
                result << ", ";
            else
                result << ", and ";
        }
        else if (i == 1 && auxes.size() == 2)
            result << " and ";

        result << auxes[i];
    }
}

/**
 * Calculate and describe the % chance of a player hitting the given monster.
 *
 * @param mi[in]            Player-visible info about the monster in question.
 * @param result[in,out]    The stringstream to append to.
 * @param weapon            The weapon you are hitting them with
 * @param verbose           Uses more flowery language (for monster info pane)
 * @param source            An attack source to use for calculations. An appropriate
 *                          one will be created if not provided.
 * @param distance          Distance from which the attack is being made. If not
 *                          provided, assume distance between player and the target.
 */
void describe_to_hit(const monster_info &mi, ostringstream &result,
                     const item_def *weapon, bool verbose, attack *source,
                     int distance)
{
    if (weapon != nullptr
        && !(is_weapon(*weapon) || is_throwable(&you, *weapon)))
    {
        return; // breadwielding
    }

    const bool melee = weapon == nullptr || !(is_range_weapon(*weapon)
                                              || is_throwable(&you, *weapon));
    int distance_from = distance > 0 ? distance
                                     : you.pos().distance_from(mi.pos);
    // On xv screen, don't show a bigger penalty than player's maximum reach,
    // even if we're the other side of the map. But if we're adjacent and
    // targetting, show correct penalty for 1 tile distance.
    if (melee)
        distance_from = min(distance_from, (int)you.reach_range());
    int acc_pct;
    if (melee)
    {
        melee_attack attk(&you, nullptr);
        acc_pct = to_hit_pct(mi, source ? *source : attk, true, false,
                             distance_from);

        describe_hit_chance(acc_pct, result, weapon, verbose, distance_from);

        vector<string> aux_names = get_player_aux_names();
        if (!aux_names.empty())
        {
            acc_pct = to_hit_pct_aux(mi, attk);
            _describe_aux_hit_chance(result, aux_names, acc_pct);
        }

        return;
    }
    else
    {
        ranged_attack attk(&you, nullptr, weapon, false);
        const bool penetrating = is_penetrating_attack(*weapon);
        acc_pct = to_hit_pct(mi, attk, false, penetrating, distance_from);
    }

    describe_hit_chance(acc_pct, result, weapon, verbose, distance_from);
}

/**
 * Describe the given hit chance and write to an string stream
 */
void describe_hit_chance(int hit_chance, ostringstream &result, const item_def *weapon,
                         bool verbose, int distance_from)
{
    if (verbose)
        result << "about ";

    result << hit_chance << "% to hit";

    if (verbose)
    {
        result << " with ";
        if (weapon == nullptr)
            result << "your " << you.hand_name(true);
        else
            result << weapon->name(DESC_YOUR, false, false, false);
    }

    if (you.duration[DUR_BLIND])
    {
        if (verbose)
            result << " (while you are blinded and from distance " << distance_from << ")";
        else
            result << " at this distance";
    }
}

static bool _visible_to(const monster_info& mi)
{
    // XXX: this duplicates player::visible_to
    const bool invis_to = you.invisible() && !mi.can_see_invisible()
                          && !you.in_water();
    return mi.attitude == ATT_FRIENDLY || (!mi.is(MB_BLIND) && !invis_to);
}

/**
 * Display the % chance of a the given monster hitting the player.
 *
 * @param mi[in]            Player-visible info about the monster in question.
 * @param result[in,out]    The stringstream to append to.
 */
static void _describe_mons_to_hit(const monster_info& mi, ostringstream &result)
{
    if (crawl_state.game_is_arena() || !crawl_state.need_save)
        return;

    const item_def* weapon = mi.inv[MSLOT_WEAPON].get();
    const bool melee = weapon == nullptr || !is_range_weapon(*weapon);
    const bool skilled = mons_class_flag(mi.type, melee ? M_FIGHTER : M_ARCHER);
    const int base_to_hit = mon_to_hit_base(mi.hd, skilled);
    const int weapon_to_hit = weapon ? weapon->plus + property(*weapon, PWPN_HIT) : 0;
    const int total_base_hit = base_to_hit + weapon_to_hit;

    int post_roll_modifiers = 0;
    if (mi.is(MB_CONFUSED))
        post_roll_modifiers += CONFUSION_TO_HIT_MALUS;

    const bool invisible = !_visible_to(mi);
    if (invisible)
        post_roll_modifiers -= total_base_hit * 35 / 100;
    else
    {
        post_roll_modifiers += TRANSLUCENT_SKIN_TO_HIT_MALUS
                               * you.get_mutation_level(MUT_TRANSLUCENT_SKIN);
        if (you.backlit(false))
            post_roll_modifiers += BACKLIGHT_TO_HIT_BONUS;
        if (you.umbra() && !mi.nightvision())
            post_roll_modifiers += UMBRA_TO_HIT_MALUS;
    }
    // We ignore pproj because monsters never have it passively.

    // We ignore the EV penalty for not being able to see an enemy because, if you
    // can't see an enemy, you can't get a monster description for them. (Except through
    // ?/M, but let's neglect that for now.)
    const int scaled_ev = you.evasion_scaled(100);

    const int to_land = weapon && is_unrandom_artefact(*weapon, UNRAND_SNIPER) ? AUTOMATIC_HIT :
                                                                total_base_hit + post_roll_modifiers;
    const int beat_ev_chance = mon_to_hit_pct(to_land, scaled_ev);

    const int scaled_sh = player_shield_class(100, false);
    const int shield_bypass = mon_shield_bypass(mi.hd);
    // ignore penalty for unseen attacker, as with EV above
    const int beat_sh_chance = mon_beat_sh_pct(shield_bypass, scaled_sh);

    const int hit_chance = beat_ev_chance * beat_sh_chance / 100;
    result << uppercase_first(mi.pronoun(PRONOUN_SUBJECTIVE)) << " "
           << conjugate_verb("have", mi.pronoun_plurality())
           << " about " << hit_chance << "% to hit you.\n";
}

/**
 * Print a bar of +s representing a given stat to a provided stream.
 *
 * @param value[in]         The current value represented by the bar. Clamped
 *                          to zero.
 * @param scale[in]         The value that each + represents.
 * @param name              The name of the bar.
 * @param result[in,out]    The stringstream to append to.
 * @param base_value[in]    The 'base' value represented by the bar, clamped to
 *                          zero. If INT_MAX, is ignored.
 */
static void _print_bar(int value, int scale, const string &name,
                       ostringstream &result, int base_value)
{
    value = max(0, value);
    base_value = max(0, base_value);

    if (base_value == INT_MAX)
        base_value = value;

    if (!name.empty())
        result << name << " ";

    const int display_max = value ? value : base_value;
    const bool currently_disabled = !value && base_value;

    if (currently_disabled)
      result << "none (normally ";

    if (display_max == 0)
        result << "none";
    else
    {
        for (int i = 0; i * scale < display_max; i++)
        {
            result << "+";
            if (i % 5 == 4)
                result << " ";
        }
    }

    if (currently_disabled)
        result << ")";

#ifdef DEBUG_DIAGNOSTICS
    if (!you.suppress_wizard)
    {
        result << " (" << value << ")";
        if (currently_disabled)
            result << " (base: " << base_value << ")";
    }
#endif
}

static string _build_bar(int value, int scale)
{
    // Round up.
    const int pips = (value + scale - 1) / scale;
    if (pips <= 0)
        return "none";
    if (pips > 8) // too many..
        return make_stringf("~%d", pips * scale);

    string bar = "";
    bar.append(min(pips, 4), '+');
    // Add a space in the middle of long bars,
    // for readability.
    if (pips > 4) {
        bar += " ";
        bar.append(min(pips - 4, 4), '+');
    }
    return bar;
}

/**
 * Returns a description of a given monster's WL.
 *
 * @param mi[in]            Player-visible info about the monster in question.
 */
static string _describe_monster_wl(const monster_info& mi)
{
    const int will = mi.willpower();
    if (will == WILL_INVULN)
    {
        if (Options.char_set == CSET_ASCII)
            return "inf";
        return "∞";
    }
    return _build_bar(will, WL_PIP);
}

/**
 * Returns a string describing a given monster's habitat.
 *
 * @param mi[in]            Player-visible info about the monster in question.
 * @return                  The habitat description.
 */
string _monster_habitat_description(const monster_info& mi)
{
    const monster_type type = mons_is_draconian_job(mi.type)
                              ? mi.draconian_subspecies()
                              : mi.type;
    if (mons_class_is_stationary(type))
        return "";

    switch (mons_habitat_type(type, mi.base_type))
    {
    case HT_AMPHIBIOUS:
        return uppercase_first(make_stringf("%s can %s water.\n",
                               mi.pronoun(PRONOUN_SUBJECTIVE),
                               mi.type == MONS_ORC_APOSTLE
                                ? "walk on" : "travel through"));
    case HT_AMPHIBIOUS_LAVA:
        return uppercase_first(make_stringf("%s can travel through lava.\n",
                               mi.pronoun(PRONOUN_SUBJECTIVE)));
    default:
        return "";
    }
}

// Size adjectives
const char* const size_adj[] =
{
    "tiny",
    "very small",
    "small",
    "medium",
    "large",
    "giant",
};
COMPILE_CHECK(ARRAYSZ(size_adj) == NUM_SIZE_LEVELS);

// This is used in monster description and on '%' screen for player size
const char* get_size_adj(const size_type size, bool ignore_medium)
{
    ASSERT_RANGE(size, 0, ARRAYSZ(size_adj));
    if (ignore_medium && size == SIZE_MEDIUM)
        return nullptr; // don't mention medium size
    return size_adj[size];
}

static string _monster_current_target_description(const monster_info &mi)
{
    // is it morally wrong to use pos to get the actual monster? Possibly...
    if (!in_bounds(mi.pos) || !monster_at(mi.pos))
        return "";
    const monster *m = monster_at(mi.pos);

    const char* pronoun = mi.pronoun(PRONOUN_SUBJECTIVE);
    const bool plural = mi.pronoun_plurality();

    ostringstream result;
    if (mi.is(MB_ALLY_TARGET))
    {
        auto allies = find_allies_targeting(*m);
        if (allies.size() == 1)
        {
            result << uppercase_first(pronoun) << " "
                   << conjugate_verb("are", plural)
                   << " currently targeted by "
                   << allies[0]->name(DESC_YOUR) << ".\n";
        }
        else
        {
            result << uppercase_first(pronoun) << " "
                   << conjugate_verb("are", plural)
                   << " currently targeted by:\n";
            for (auto *a : allies)
                result << "  " << a->name(DESC_YOUR) << "\n";
        }
    }

    // TODO: this might be ambiguous, give a relative position?
    if (mi.attitude == ATT_FRIENDLY && m->get_foe())
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("are", plural)
               << " currently targeting "
               << m->get_foe()->name(DESC_THE) << ".\n";
    }

    return result.str();
}

struct TableCell
{
    string   label;
    string   value;
    colour_t colour;
};

// TODO: This is similar to column_composer. Deduplicate?
class TablePrinter
{
private:
    vector<vector<TableCell>> rows;
    int fixed_column_num;
    int fixed_column_width;

public:
    TablePrinter()
        : fixed_column_num(0), fixed_column_width(0)
    {}

    TablePrinter(int column_num, int total_width)
        : fixed_column_num(column_num), fixed_column_width(total_width / column_num)
    {}

    void AddRow()
    {
        rows.push_back({});
    }

    void AddCell(string label = "", string value = "", colour_t colour = LIGHTGREY)
    {
        if (fixed_column_num > 0 && (int)rows[rows.size() - 1].size() >= fixed_column_num)
            AddRow();
        rows[rows.size() - 1].push_back({label, value, colour});
    }

    int NumCells() const
    {
        int count = 0;
        for (const auto& row : rows)
            count += row.size();

        return count;
    }

    void Print(ostringstream &result)
    {
        vector<int> labels_lengths_by_col;
        for (size_t row = 0; row < rows.size(); ++row)
        {
            for (size_t col = 0; col < rows[row].size(); ++col)
            {
                const int label_len = codepoints(rows[row][col].label);
                if (col == labels_lengths_by_col.size())
                    labels_lengths_by_col.push_back(label_len);
                else
                    labels_lengths_by_col[col] = max(labels_lengths_by_col[col], label_len);
            }
        }
        const int cell_len = fixed_column_width > 0 ? fixed_column_width
                                : 80 / max(1, (int)labels_lengths_by_col.size());

        for (const auto &row : rows)
        {
            for (size_t col = 0; col < row.size(); ++col)
            {
                const TableCell &cell = row[col];
                if (cell.label.empty())  // padding
                {
                    result << string(cell_len, ' ');
                    continue;
                }

                const int label_len = labels_lengths_by_col[col];
                const string label = padded_str(cell.label, label_len, true);
                const string body = make_stringf("%s: %s",
                                                 label.c_str(),
                                                 cell.value.c_str());
                result << colourize_str(padded_str(body, cell_len), cell.colour);
            }
            result << "\n";
        }
    }
};

// Converts a numeric resistance to its symbolic counterpart.
// Can handle any maximum level. The default is for single level resistances
// (the most common case). Negative resistances are allowed.
// Resistances with a maximum of up to 4 are spaced (arbitrary choice), and
// starting at 5 levels, they are continuous.
// params:
//  level : actual resistance level
//  max : maximum number of levels of the resistance
//  immune : overwrites normal pip display for full immunity
string desc_resist(int level, int max, bool immune, bool allow_spacing)
{
    if (max < 1)
        return "";

    if (immune)
        return Options.char_set == CSET_ASCII ? "inf" : "\u221e "; //"∞"

    string sym;
    const bool spacing = allow_spacing && max < 5;

    while (max > 0)
    {
        if (level == 0)
            sym += ".";
        else if (level > 0)
        {
            sym += "+";
            --level;
        }
        else // negative resistance
        {
            sym += "x";
            ++level;
        }
        sym += (spacing) ? " " : "";
        --max;
    }
    return sym;
}

static string _res_name(mon_resist_flags res)
{
    switch (res)
    {
    case MR_RES_FIRE:   return "rF";
    case MR_RES_COLD:   return "rC";
    case MR_RES_POISON: return "rPois";
    case MR_RES_ELEC:   return "rElec";
    case MR_RES_NEG:    return "rNeg";
    case MR_RES_CORR:   return "rCorr";
    default:            return "rEggplant";
    }
}

static void _desc_mon_resist(TablePrinter &pr,
                             resists_t resist_set, mon_resist_flags res)
{
    const int level = get_resist(resist_set, res);
    const int max = (res == MR_RES_POISON || res == MR_RES_ELEC) ? 1 : 3; // lies
    const string desc = desc_resist(level, max, level == 3, false);
    pr.AddCell(_res_name(res), desc, level ? LIGHTGREY : DARKGREY);
}

static void _add_resist_desc(TablePrinter &pr, resists_t resist_set)
{
    const mon_resist_flags common_resists[] =
        { MR_RES_FIRE, MR_RES_COLD, MR_RES_POISON, MR_RES_NEG, MR_RES_ELEC };

    bool found = false;
    for (mon_resist_flags rflags : common_resists)
        if (get_resist(resist_set, rflags))
            found = true;
    if (!found)
        return;

    pr.AddRow();
    for (mon_resist_flags rflags : common_resists)
        _desc_mon_resist(pr, resist_set, rflags);
}

static void _desc_mon_death_explosion(ostringstream &result,
                                      const monster_info &mi)
{
    if (mi.type == MONS_LURKING_HORROR)
        return; // no damage number
    const dice_def dam = mon_explode_dam(mi.type, mi.hd);
    result << "Explosion damage: " << dam.num << "d" << dam.size << "\n";
}

// Describe a monster's (intrinsic) resistances, speed and a few other
// attributes.
static string _monster_stat_description(const monster_info& mi, bool mark_spells)
{
    if (mons_is_sensed(mi.type) || mons_is_projectile(mi.type))
        return "";

    ostringstream result;

    TablePrinter pr;

    pr.AddRow();
    pr.AddCell("Max HP", mi.get_max_hp_desc());
    pr.AddCell("Will", _describe_monster_wl(mi));
    pr.AddCell("AC", _build_bar(mi.ac, 5));
    pr.AddCell("EV", _build_bar(mi.base_ev, 5));
    if (mi.sh / 2 > 0)  // rescale to match player SH
        pr.AddCell("SH", _build_bar(mi.sh / 2, 5));
    else
        pr.AddCell(); // ensure alignment

    const resists_t resist = mi.resists();
    _add_resist_desc(pr, resist);

    // Less important common properties. Arguably should be lower down.
    const size_type sz = mi.body_size();
    const string size_desc = sz == SIZE_LITTLE ? "V. Small" : uppercase_first(get_size_adj(sz));
    const auto holiness = mons_class_holiness(mi.type);
    const string holi = holiness == MH_NONLIVING ? "Nonliv."
                                                 : single_holiness_description(holiness);
    pr.AddRow();
    if (mi.threat != MTHRT_UNDEF && !mons_class_is_peripheral(mi.type))
        pr.AddCell("Threat", _get_threat_desc(mi.threat));
    else // ?/m
        pr.AddCell(); // ensure alignment
    pr.AddCell("Class", uppercase_first(holi).c_str());
    pr.AddCell("Size", size_desc.c_str());
    pr.AddCell("Int", intelligence_description(mi.intel()));
    if (mi.is(MB_SICK) || mi.is(MB_NO_REGEN))
        pr.AddCell("Regen", "None");
    else if (mons_class_fast_regen(mi.type) || mi.is(MB_REGENERATION) || mi.is(MB_GUARDIAN))
        pr.AddCell("Regen", make_stringf("%d/turn", mi.regen_rate(1)));
                                        // (Wait, what's a 'turn'?)

    pr.Print(result);

    result << mi.speed_description() << "\n\n";

    if (crawl_state.game_started)
    {
        result << "You have ";
        describe_to_hit(mi, result, you.weapon(), true);
        if (mi.incapacitated()) // Affects ev and sh
            result << " (while incapacitated)";
        else if (mi.base_ev != mi.ev)
            result << " (at present)";
        result << ".\n";
    }
    result << _monster_attacks_description(mi);
    if (crawl_state.game_started)
    {
        if (mi.attitude == ATT_HOSTILE && (mi.is(MB_SLEEPING) || mi.is(MB_DORMANT)
        || mi.is(MB_UNAWARE) || mi.is(MB_WANDERING)))
        {
            result << _monster_notice_chance(mi);
        }
    }

    const mon_resist_flags special_resists[] =
    {
        MR_RES_STEAM,     MR_RES_CORR,
        MR_RES_DAMNATION, MR_RES_MIASMA,  MR_RES_TORMENT,
    };

    vector<string> extreme_resists;
    vector<string> high_resists;
    vector<string> base_resists;
    vector<string> suscept;

    for (mon_resist_flags rflags : special_resists)
    {
        int level = get_resist(resist, rflags);

        if (level != 0)
        {
            const char* attackname = _get_resist_name(rflags);
            if (rflags == MR_RES_DAMNATION || rflags == MR_RES_TORMENT)
                level = 3; // one level is immunity
            level = max(level, -1);
            level = min(level,  3);
            switch (level)
            {
                case -1:
                    suscept.emplace_back(attackname);
                    break;
                case 1:
                    base_resists.emplace_back(attackname);
                    break;
                case 2:
                    high_resists.emplace_back(attackname);
                    break;
                case 3:
                    extreme_resists.emplace_back(attackname);
                    break;
            }
        }
    }

    if (mi.is(MB_UNBLINDABLE))
        extreme_resists.emplace_back("blinding");
    // Resists flooding but still dies on falling into deep water.
    if (mi.is(MB_RES_DROWN))
        base_resists.emplace_back("drowning");

    if (mi.props.exists(CLOUD_IMMUNE_MB_KEY) && mi.props[CLOUD_IMMUNE_MB_KEY])
        extreme_resists.emplace_back("clouds of all kinds");

    vector<string> resist_descriptions;
    if (!extreme_resists.empty())
    {
        const string tmp = "immune to "
            + comma_separated_line(extreme_resists.begin(),
                                   extreme_resists.end());
        resist_descriptions.push_back(tmp);
    }
    if (!high_resists.empty())
    {
        const string tmp = "very resistant to "
            + comma_separated_line(high_resists.begin(), high_resists.end());
        resist_descriptions.push_back(tmp);
    }
    if (!base_resists.empty())
    {
        const string tmp = "resistant to "
            + comma_separated_line(base_resists.begin(), base_resists.end());
        resist_descriptions.push_back(tmp);
    }

    const char* pronoun = mi.pronoun(PRONOUN_SUBJECTIVE);
    const bool plural = mi.pronoun_plurality();

    if (mi.has_unusual_items())
    {
        const vector<string> unusual_items = mi.get_unusual_items();

        result << uppercase_first(pronoun) << " ";
        (!mons_class_is_animated_weapon(mi.type) ?
            result << conjugate_verb("have", plural)
                   << " an unusual item: "
                   << comma_separated_line(unusual_items.begin(),
                                           unusual_items.end()) :
            result << conjugate_verb("are", plural)
                   << " an unusual item")
               << ".\n";
    }

    if (!resist_descriptions.empty())
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("are", plural) << " "
               << comma_separated_line(resist_descriptions.begin(),
                                       resist_descriptions.end(),
                                       "; and ", "; ")
               << ".\n";
    }

    // Is monster susceptible to anything? (On a new line.)
    if (!suscept.empty())
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("are", plural) << " susceptible to "
               << comma_separated_line(suscept.begin(), suscept.end())
               << ".\n";
    }

    if (mi.is(MB_CHAOTIC))
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("are", plural)
               << " vulnerable to silver and hated by Zin.\n";
    }

    if (mons_class_flag(mi.type, M_STATIONARY)
        && !mons_is_tentacle_or_tentacle_segment(mi.type))
    {
        result << uppercase_first(pronoun) << " cannot move.\n";
    }

    if (mons_class_flag(mi.type, M_COLD_BLOOD)
        && get_resist(resist, MR_RES_COLD) <= 0)
    {
        result << uppercase_first(pronoun)
               << " " << conjugate_verb("are", plural)
               << " cold-blooded and may be slowed by cold attacks.\n";
    }

    if (mi.can_see_invisible())
        result << uppercase_first(pronoun) << " can see invisible.\n";

    if (mons_class_flag(mi.type, M_BURROWS))
        result << uppercase_first(pronoun) << " can burrow through diggable terrain.\n";

    // check item use to exclude ranged dancing weapons, who will fire in melee
    // range, but don't really "use" a weapon.
    if (mons_class_flag(mi.type, M_PREFER_RANGED) && mi.itemuse() > MONUSE_OPEN_DOORS)
        result << uppercase_first(pronoun) << " can use ranged and thrown weapons in melee range.\n";

    if (mons_class_flag(mi.type, M_ACID_SPLASH))
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("inflict", plural)
               << " 1d5 acid damage when struck in melee.\n";
    }

    // Insubstantialness should take priority.
    if (mons_class_flag(mi.type, M_INSUBSTANTIAL))
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("are", plural)
               << " insubstantial and immune to ensnarement.\n";
    }
    else if (mons_class_flag(mi.type, M_AMORPHOUS))
    {
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("are", plural)
               << " amorphous and immune to ensnarement.\n";
    }

    // XXX: could mention "immune to dazzling" here, but that's spammy, since
    // it's true of such a huge number of monsters. (undead, statues, plants).
    // Might be better to have some place where players can see holiness &
    // information about holiness.......?

    if (mi.type == MONS_SHADOWGHAST)
    {
        // Cf. monster::action_energy() in monster.cc.
        result << uppercase_first(pronoun) << " "
               << conjugate_verb("cover", plural)
               << " ground more quickly when invisible.\n";
    }

    if (mi.type == MONS_ROYAL_JELLY)
    {
        result << "It will release varied jellies when damaged or killed, with"
            " the number of jellies proportional to the amount of damage.\n";
        result << "It will release all of its jellies when polymorphed.\n";
    }

    if (mi.type == MONS_STAR_JELLY)
    {
        dice_def dmg = zap_damage(ZAP_SHOOTING_STAR, 150, true, false);
        result << "Shooting star damage: " << dmg.num << "d" << dmg.size << " (x3)\n";
    }

    if (mi.airborne())
        result << uppercase_first(pronoun) << " can fly.\n";

    if (in_good_standing(GOD_ZIN, 0) && !mi.pos.origin() && monster_at(mi.pos))
    {
        recite_counts retval;
        monster *m = monster_at(mi.pos);
        auto eligibility = zin_check_recite_to_single_monster(m, retval);
        if (eligibility == RE_INELIGIBLE)
        {
            result << uppercase_first(pronoun) <<
                    " cannot be affected by reciting Zin's laws.";
        }
        else if (eligibility == RE_TOO_STRONG)
        {
            result << uppercase_first(pronoun) << " "
                   << conjugate_verb("are", plural)
                   << " too strong to be affected by reciting Zin's laws.";
        }
        else // RE_ELIGIBLE || RE_RECITE_TIMER
        {
            result << uppercase_first(pronoun) <<
                            " can be affected by reciting Zin's laws.";
        }

        if (you.wizard)
        {
            result << " (Recite power:" << zin_recite_power()
                   << ", Hit dice:" << mi.hd << ")";
        }
        result << "\n";
    }

    if (mon_explodes_on_death(mi.type))
        _desc_mon_death_explosion(result, mi);

    if (mi.type == MONS_BATTLESPHERE || mi.type == MONS_CHAOS_BATTLESHAPE)
    {
        dice_def dam = battlesphere_damage_from_hd(mi.hd);
        result << "Projectile damage: " << dam.num << "d" << dam.size << "\n";
        if (mi.type == MONS_CHAOS_BATTLESHAPE)
        {
            dam = zap_damage(ZAP_CHAOS_BATTLESHAPE_FINALE, you.experience_level, false, false);
            result << "Chaos blast: " << dam.num << "d" << dam.size << "\n";

            dam = zap_damage(ZAP_SHOOTING_STAR, 30 + you.experience_level * 3, false, false);
            result << "Shooting stars: " << dam.num << "d" << dam.size << "\n";
        }
    }
    else if (mi.type == MONS_BURSTSHROOM)
    {
        const dice_def dam = mi.summoner_id == MID_PLAYER
            ? get_form(transformation::spore)->get_special_damage(false)
            : zap_damage(ZAP_BURSTSPORE, mi.hd * 10, true, false);
        result << "Spore damage: " << dam.num << "d" << dam.size << "\n";
    }

    // Flying monsters can't be forced to fall into liquids these days.
    if (!(mi.airborne()))
        result << _monster_habitat_description(mi);

    // Hightlight means of interacting with doors.
    if (mi.itemuse() > MONUSE_NOTHING && mi.itemuse() != NUM_MONUSE &&
        !mons_class_is_stationary(mi.type))
    {
        if (mon_shape_is_humanoid(get_mon_shape(mi.type)))
            result << uppercase_first(pronoun) << " can open doors.\n";
        else
        {
            result << "Despite " << mi.pronoun(PRONOUN_POSSESSIVE)
                   << " appearance, " << pronoun << " can open doors.\n";
        }
    }
    else if (mons_class_flag(mi.type, M_CRASH_DOORS))
        result << uppercase_first(pronoun) << " can crash through doors.\n";
    else if (mons_class_flag(mi.type, M_EAT_DOORS))
        result << uppercase_first(pronoun) << " can eat doors.\n";

    result << _monster_spells_description(mi, mark_spells);

    return result.str();
}

branch_type serpent_of_hell_branch(monster_type m)
{
    switch (m)
    {
    case MONS_SERPENT_OF_HELL_COCYTUS:
        return BRANCH_COCYTUS;
    case MONS_SERPENT_OF_HELL_DIS:
        return BRANCH_DIS;
    case MONS_SERPENT_OF_HELL_TARTARUS:
        return BRANCH_TARTARUS;
    case MONS_SERPENT_OF_HELL:
        return BRANCH_GEHENNA;
    default:
        die("bad serpent of hell monster_type");
    }
}

string serpent_of_hell_flavour(monster_type m)
{
    return lowercase_string(branches[serpent_of_hell_branch(m)].shortname);
}

static string _desc_foxfire_dam(const monster_info &mi)
{
    bolt beam;
    zappy(ZAP_FOXFIRE, mi.hd, mi.attitude != ATT_FRIENDLY, beam);
    return make_stringf("%dd%d", beam.damage.num, beam.damage.size);
}

static string _desc_shooting_star_dam(const monster_info &mi)
{
    bolt beam;
    zappy(ZAP_SHOOTING_STAR, mi.hd, mi.attitude != ATT_FRIENDLY, beam);
    return make_stringf("%dd%d", beam.damage.num, beam.damage.size);
}

static string _desc_splinterfrost_dam(const monster_info &mi)
{
    bolt beam;
    int pow = mi.hd;
    if (mi.props.exists(SPLINTERFROST_POWER_KEY))
        pow = mi.props[SPLINTERFROST_POWER_KEY].get_int();
    zappy(ZAP_SPLINTERFROST_FRAGMENT, pow, mi.summoner_id != MID_PLAYER, beam);
    return make_stringf("%dd%d", beam.damage.num, beam.damage.size);
}

// Fetches the monster's database description and reads it into inf.
void get_monster_db_desc(const monster_info& mi, describe_info &inf,
                         bool &has_stat_desc, bool mark_spells)
{
    if (inf.title.empty())
        inf.title = getMiscString(mi.common_name(DESC_DBNAME) + " title");
    if (inf.title.empty())
        inf.title = uppercase_first(mi.full_name(DESC_A)) + ".";

    string db_name;

    if (mi.props.exists(DBNAME_KEY))
        db_name = mi.props[DBNAME_KEY].get_string();
    else if (mi.mname.empty())
        db_name = mi.db_name();
    else
        db_name = mi.full_name(DESC_PLAIN);

    if (mons_species(mi.type) == MONS_SERPENT_OF_HELL)
        db_name += " " + serpent_of_hell_flavour(mi.type);
    if (mi.type == MONS_ORC_APOSTLE && mi.attitude == ATT_FRIENDLY)
        db_name = "orc apostle follower";

    // Don't get description for player ghosts.
    if (mi.type != MONS_PLAYER_GHOST && mi.type != MONS_PLAYER_ILLUSION)
        inf.body << getLongDescription(db_name);

    // And quotes {due}
    inf.quote = getQuoteString(db_name);

    string symbol;
    symbol += get_monster_data(mi.type)->basechar;
    if (isaupper(symbol[0]))
        symbol = "cap-" + symbol;

    string quote2;
    if (!mons_is_unique(mi.type))
    {
        string symbol_prefix = "__" + symbol + "_prefix";
        inf.prefix = getLongDescription(symbol_prefix);

        string symbol_suffix = "__" + symbol + "_suffix";
        quote2 = getQuoteString(symbol_suffix);
    }

    if (!inf.quote.empty() && !quote2.empty())
        inf.quote += "\n";
    inf.quote += quote2;

    const string it = mi.pronoun(PRONOUN_SUBJECTIVE);
    const string it_o = mi.pronoun(PRONOUN_OBJECTIVE);
    const string It = uppercase_first(it);
    const string is = conjugate_verb("are", mi.pronoun_plurality());

    switch (mi.type)
    {
    case MONS_RED_DRACONIAN:
    case MONS_WHITE_DRACONIAN:
    case MONS_GREEN_DRACONIAN:
    case MONS_PALE_DRACONIAN:
    case MONS_BLACK_DRACONIAN:
    case MONS_YELLOW_DRACONIAN:
    case MONS_PURPLE_DRACONIAN:
    case MONS_GREY_DRACONIAN:
    case MONS_DRACONIAN_SHIFTER:
    case MONS_DRACONIAN_SCORCHER:
    case MONS_DRACONIAN_ANNIHILATOR:
    case MONS_DRACONIAN_STORMCALLER:
    case MONS_DRACONIAN_MONK:
    case MONS_DRACONIAN_KNIGHT:
    {
        inf.body << "\n" << _describe_draconian(mi) << "\n";
        break;
    }

    case MONS_PLAYER_GHOST:
        inf.body << "The apparition of " << get_ghost_description(mi) << ".\n";
        if (mi.props.exists(MIRRORED_GHOST_KEY))
            inf.body << "It looks just like you...spooky!\n";
        break;

    case MONS_PLAYER_ILLUSION:
        inf.body << "An illusion of " << get_ghost_description(mi) << ".\n";
        break;

    case MONS_PANDEMONIUM_LORD:
    {
        string descriptor = mi.props.exists(XOM_PAN_LORD_DESC) ? mi.props[XOM_PAN_LORD_DESC].get_string()
                                                               : "";
        inf.body << _describe_demon(mi.mname, mi.airborne(), mi.ghost_colour, descriptor) << "\n";
    }
        break;

    case MONS_MUTANT_BEAST:
        // vault renames get their own descriptions
        if (mi.mname.empty() || !mi.is(MB_NAME_REPLACE))
            inf.body << _describe_mutant_beast(mi) << "\n";
        break;

    case MONS_BLOCK_OF_ICE:
        if (mi.is(MB_SLOWLY_DYING))
            inf.body << "\nIt is quickly melting away.\n";
        break;

    case MONS_BRIAR_PATCH: // death msg uses "crumbling"
    case MONS_PILLAR_OF_SALT:
        // XX why are these "quick" here but "slow" elsewhere??
        if (mi.is(MB_SLOWLY_DYING))
            inf.body << "\nIt is quickly crumbling away.\n";
        break;

    case MONS_FOXFIRE:
        inf.body << "\nIt deals " << _desc_foxfire_dam(mi) << " fire damage.\n";
        break;

    case MONS_SHOOTING_STAR:
        inf.body << "\nIt deals " << _desc_shooting_star_dam(mi) << " damage.\n";
        break;

    case MONS_SPLINTERFROST_BARRICADE:
        inf.body << "\nIt deals " << _desc_splinterfrost_dam(mi) << " damage when destroyed.\n";
        break;

    case MONS_PROGRAM_BUG:
        inf.body << "If this monster is a \"program bug\", then it's "
                "recommended that you save your game and reload. Please report "
                "monsters who masquerade as program bugs or run around the "
                "dungeon without a proper description to the authorities.\n";
        break;

    default:
        break;
    }

    if (mons_class_is_fragile(mi.type))
    {
        if (mi.is(MB_CRUMBLING))
            inf.body << "\nIt is quickly crumbling away.\n";
        else if (mi.is(MB_WITHERING))
            inf.body << "\nIt is quickly withering away.\n";
        else if (mi.holi & (MH_NONLIVING))
            inf.body << "\nIf struck, it will crumble away soon after.\n";
        else
            inf.body << "\nIf struck, it will die soon after.\n";
    }

    if (!mons_is_unique(mi.type))
    {
        string symbol_suffix = "__";
        symbol_suffix += symbol;
        symbol_suffix += "_suffix";

        string suffix = getLongDescription(symbol_suffix)
                      + getLongDescription(symbol_suffix + "_examine");

        if (!suffix.empty())
            inf.body << "\n" << suffix;
    }

    const int curse_power = mummy_curse_power(mi.type);
    if (curse_power && !mi.is(MB_SUMMONED))
    {
        inf.body << "\n" << It << " will inflict a ";
        if (curse_power > 10)
            inf.body << "powerful ";
        inf.body << "necromantic curse on "
                 << mi.pronoun(PRONOUN_POSSESSIVE) << " foe when destroyed.\n";
    }

    // Get information on resistances, speed, etc.
    string result = _monster_stat_description(mi, mark_spells);
    if (!result.empty())
    {
        inf.body << "\n" << result;
        has_stat_desc = true;
    }

    bool did_stair_use = false;
    if (!mons_class_can_use_stairs(mi.type))
    {
        inf.body << It << " " << is << " incapable of using stairs.\n";
        did_stair_use = true;
    }

    result = _monster_current_target_description(mi);
    if (!result.empty())
        inf.body << "\n" << result;

    if (mi.is(MB_KNOWN_INVIS))
    {
        inf.body << "\n<magenta>"
                 << It << " " << is << " currently invisible to you and "
                 << "you have merely inferred " << mi.pronoun(PRONOUN_POSSESSIVE)
                 << " position. " << uppercase_first(mi.pronoun(PRONOUN_POSSESSIVE))
                 << " current health and status is unknown to you and your"
                    " accuracy and defence against " << mi.pronoun(PRONOUN_POSSESSIVE)
                 << " attacks is reduced. </magenta>";
    }
    else if (mi.is(MB_REMEMBERED_INVIS))
    {
        inf.body << "\n<magenta>"
                 << It << " " << is << " currently invisible to you and "
                 << mi.pronoun(PRONOUN_POSSESSIVE) << " true position is unknown, "
                 << "but " << it << " was last observed here."
                 << "</magenta>";
    }

    if (mi.is(MB_SUMMONED))
    {
        inf.body << "\nThis monster has been ";

        // XXX: Expand this for better descriptions of some other types of
        //      non-abjurable summons?
        if (mi.is(MB_ABJURABLE))
            inf.body << "temporarily summoned to this location. ";
        else if (mi.is(MB_MINION))
            inf.body << "created by magic and is temporary. ";

        // TODO: hacks; convert angered_by_attacks to a monster_info check
        // (but on the other hand, it is really limiting to not have access
        // to the monster...)
        if (!mi.pos.origin() && monster_at(mi.pos)
                                && monster_at(mi.pos)->angered_by_attacks()
                                && mi.attitude == ATT_FRIENDLY)
        {
            inf.body << "If angered " << it
                                      << " will immediately vanish, yielding ";
        }
        else
            inf.body << "Killing " << it_o << " yields ";
        inf.body << "no experience or items";

        if (!did_stair_use)
            inf.body << "; " << it << " " << is << " incapable of using stairs";

        inf.body << ".\n";
    }
    else if (mi.is(MB_NO_REWARD))
        inf.body << "\nKilling this monster yields no experience or items.";
    else if (mons_class_leaves_hide(mi.type))
    {
        inf.body << "\nIf " << it << " " << is <<
                    " slain, it may be possible to recover "
                 << mi.pronoun(PRONOUN_POSSESSIVE)
                 << " hide, which can be used as armour.\n";
    }

    if (!inf.quote.empty())
        inf.quote += "\n";

#ifdef DEBUG_DIAGNOSTICS
    if (you.suppress_wizard)
        return;
    if (mi.pos.origin() || !monster_at(mi.pos))
        return; // not a real monster
    monster& mons = *monster_at(mi.pos);

    if (mons.has_originating_map())
    {
        inf.body << make_stringf("\nPlaced by map: %s",
                                 mons.originating_map().c_str());
    }

    inf.body << "\nMonster health: "
             << mons.hit_points << "/" << mons.max_hit_points << "\n";

    const actor *mfoe = mons.get_foe();
    inf.body << "Monster foe: "
             << (mfoe? mfoe->name(DESC_PLAIN, true)
                 : "(none)");

    vector<string> attitude;
    if (mons.friendly())
        attitude.emplace_back("friendly");
    if (mons.neutral())
        attitude.emplace_back("neutral");
    if (mons.good_neutral())
        attitude.emplace_back("good_neutral");
    if (mons.pacified())
        attitude.emplace_back("pacified");
    if (mons.wont_attack())
        attitude.emplace_back("wont_attack");
    if (!attitude.empty())
    {
        string att = comma_separated_line(attitude.begin(), attitude.end(),
                                          "; ", "; ");
        if (mons.has_ench(ENCH_FRENZIED))
            inf.body << "; frenzied and wild (otherwise " << att << ")";
        else
            inf.body << "; " << att;
    }
    else if (mons.has_ench(ENCH_FRENZIED))
        inf.body << "; frenzied and wild";

    inf.body << "\n\nHas holiness: ";
    inf.body << holiness_description(mi.holi);
    inf.body << ".";

    const monster_spells &hspell_pass = mons.spells;
    bool found_spell = false;

    for (unsigned int i = 0; i < hspell_pass.size(); ++i)
    {
        if (!found_spell)
        {
            inf.body << "\n\nMonster Spells:\n";
            found_spell = true;
        }

        inf.body << "    " << i << ": "
                 << spell_title(hspell_pass[i].spell)
                 << " (";
        if (hspell_pass[i].flags & MON_SPELL_EMERGENCY)
            inf.body << "emergency, ";
        if (hspell_pass[i].flags & MON_SPELL_NATURAL)
            inf.body << "natural, ";
        if (hspell_pass[i].flags & MON_SPELL_MAGICAL)
            inf.body << "magical, ";
        if (hspell_pass[i].flags & MON_SPELL_WIZARD)
            inf.body << "wizard, ";
        if (hspell_pass[i].flags & MON_SPELL_PRIEST)
            inf.body << "priest, ";
        if (hspell_pass[i].flags & MON_SPELL_VOCAL)
            inf.body << "vocal, ";
        if (hspell_pass[i].flags & MON_SPELL_BREATH)
            inf.body << "breath, ";
        inf.body << (int) hspell_pass[i].freq << ")";
    }

    bool has_item = false;
    for (mon_inv_iterator ii(mons); ii; ++ii)
    {
        if (!has_item)
        {
            inf.body << "\n\nMonster Inventory:\n";
            has_item = true;
        }
        inf.body << "    " << ii.slot() << ": "
                 << ii->name(DESC_A, false, true);
    }

    if (mons.props.exists(BLAME_KEY))
    {
        inf.body << "\n\nMonster blame chain:\n";

        const CrawlVector& blame = mons.props[BLAME_KEY].get_vector();

        for (const auto &entry : blame)
            inf.body << "    " << entry.get_string() << "\n";
    }
    inf.body << "\n\n" << debug_constriction_string(&mons);
#endif
}

static formatted_string _get_monster_status_descriptions(const monster_info& mi)
{
    vector<string> descriptors = get_monster_status_descriptors(mi);
    if (descriptors.empty())
        return formatted_string();

    ostringstream out;
    for (string& tag : descriptors)
    {
        const string key = make_stringf("%s monstatus", tag.c_str());
        string lookup = getLongDescription(key);
        if (lookup.empty())
            continue;

        out << "<w>" << uppercase_first(tag) << ":</w>\n";

        // Wordwrap and indent slightly.
        linebreak_string(lookup, 77);
        lookup = replace_all(lookup, "\n", "\n   ");

        out << "   " << lookup << "\n\n";
    }

    return formatted_string::parse_string(out.str());
}

int describe_monster(const monster_info &mi, const string& /*footer*/)
{
    bool has_stat_desc = false;
    describe_info inf;
    formatted_string desc;

#ifdef USE_TILE_WEB
    // mark the spellset (XX, separate mi field?)
    get_monster_db_desc(mi, inf, has_stat_desc, true);
#else
    get_monster_db_desc(mi, inf, has_stat_desc);
#endif

    spellset spells = monster_spellset(mi);

    auto vbox = make_shared<Box>(Widget::VERT);
    auto title_hbox = make_shared<Box>(Widget::HORZ);

#ifdef USE_TILE_LOCAL
    auto dgn = make_shared<Dungeon>();
    dgn->width = dgn->height = 1;
    dgn->buf().add_monster(mi, 0, 0);
    title_hbox->add_child(std::move(dgn));
#endif

    auto title = make_shared<Text>();
    title->set_text(inf.title);
    title->set_margin_for_sdl(0, 0, 0, 10);
    title_hbox->add_child(std::move(title));

    title_hbox->set_cross_alignment(Widget::CENTER);
    title_hbox->set_margin_for_crt(0, 0, 1, 0);
    title_hbox->set_margin_for_sdl(0, 0, 20, 0);
    vbox->add_child(std::move(title_hbox));

    desc += inf.body.str();
    if (crawl_state.game_is_hints())
        desc += formatted_string(hints_describe_monster(mi, has_stat_desc));
    desc += inf.footer;
    string raw_desc = trimmed_string(desc); // forces us back to a colour string

#ifdef USE_TILE_WEB
    // the spell list is delimited so that we can later replace this substring
    // with a placeholder marker; remove the delimiters for console display
    desc = formatted_string::parse_string(
        replace_all(
            replace_all(raw_desc, SPELL_LIST_BEGIN, ""),
            SPELL_LIST_END, ""));
#else
    desc = formatted_string::parse_string(raw_desc);
#endif

    const formatted_string quote = formatted_string(trimmed_string(inf.quote));
    const formatted_string status_desc = _get_monster_status_descriptions(mi);


    auto desc_sw = make_shared<Switcher>();
    auto more_sw = make_shared<Switcher>();
    desc_sw->current() = 0;
    more_sw->current() = 0;

    const string mores[3] =
    {
        "[<w>!</w>]: <w>Description</w>",
        "[<w>!</w>]: Description",
        "[<w>!</w>]: Description",
    };

    const formatted_string *content[3] = { &desc, &status_desc, &quote };
    const int num_modes = 1 + !status_desc.empty() + !inf.quote.empty();

    for (int i = 0; i < 3; i++)
    {
        // Skip absent information.
        if (i == 1 && status_desc.empty())
            continue;
        if (i == 2 && inf.quote.empty())
            break;

        auto text = make_shared<Text>(content[i]->trim());
        auto scroller = make_shared<Scroller>();
        text->set_wrap_text(true);
        scroller->set_child(text);
        desc_sw->add_child(std::move(scroller));

        string more = make_stringf("%s%s%s", mores[i].c_str(),
            !status_desc.empty()
                ? i == 1 ? "|<w>Statuses</w>" : "|Statuses"
                : "",
            !inf.quote.empty()
                ? i == 2 ? "|<w>Quote</w>" : "|Quote"
                : "");

        more_sw->add_child(make_shared<Text>(
                formatted_string::parse_string(more)));
    }

    more_sw->set_margin_for_sdl(20, 0, 0, 0);
    more_sw->set_margin_for_crt(1, 0, 0, 0);
    desc_sw->expand_h = false;
    desc_sw->align_x = Widget::STRETCH;
    vbox->add_child(desc_sw);
    if (!inf.quote.empty() || !status_desc.empty())
        vbox->add_child(more_sw);

#ifdef USE_TILE_LOCAL
    vbox->max_size().width = tiles.get_crt_font()->char_width()*80;
#endif

    auto popup = make_shared<ui::Popup>(std::move(vbox));

    bool done = false;
    int lastch;
    popup->on_keydown_event([&](const KeyEvent& ev) {
        const auto key = ev.key();
        lastch = key;
        done = ui::key_exits_popup(key, true);
        if (key == '!')
        {
            // Cycle mode (skipping absent ones)
            int n = (desc_sw->current() + 1);
            if (n >= num_modes)
                n = 0;

            desc_sw->current() = more_sw->current() = n;
#ifdef USE_TILE_WEB
            tiles.json_open_object();
            tiles.json_write_int("pane", n);
            tiles.ui_state_change("describe-monster", 0);
#endif
        }
        if (desc_sw->current_widget()->on_event(ev))
            return true;
        const vector<pair<spell_type,char>> spell_map = map_chars_to_spells(spells);
        auto entry = find_if(spell_map.begin(), spell_map.end(),
                [key](const pair<spell_type,char>& e) { return e.second == key; });
        if (entry == spell_map.end())
            return false;
        describe_spell(entry->first, &mi, nullptr);
        return true;
    });

#ifdef USE_TILE_WEB
    tiles.json_open_object();
    tiles.json_write_string("title", inf.title);

    string desc_without_spells = raw_desc;
    if (!spells.empty())
    {
        // TODO: webtiles could could just look for these delimiters? But I'm
        // fixing a bug very close to release so I'm not going to change this
        // now -advil
        auto start = desc_without_spells.find(SPELL_LIST_BEGIN);
        auto end = desc_without_spells.find(SPELL_LIST_END);
        if (start == string::npos || end == string::npos || start >= end)
            desc_without_spells += "\n\nBUGGY SPELLSET\n\nSPELLSET_PLACEHOLDER";
        else
        {
            const size_t len = end + (string(SPELL_LIST_END) + "\n").size() - start;
            desc_without_spells.replace(start, len, "SPELLSET_PLACEHOLDER");
        }
    }
    tiles.json_write_string("body", desc_without_spells);
    tiles.json_write_string("quote", quote);
    tiles.json_write_string("status", status_desc.to_colour_string());
    write_spellset(spells, nullptr, &mi);

    {
        tile_with_flags_t t = tileidx_monster(mi);
        tileidx_t t0 = t.tile();
        tile_flag_t flag = t.flags();

        if (!mons_class_is_stationary(mi.type) || mi.type == MONS_TRAINING_DUMMY)
        {
            tileidx_t mcache_idx = mcache.register_monster(mi);
            t0 = mcache_idx ? mcache_idx : t0;
            t.set_tile(t0);
        }

        tiles.json_write_int("fg_idx", t0);
        tiles.json_write_name("flag");
        tiles.write_tile_with_flags(flag);
        tiles.json_write_icons(status_icons_for(mi));

        if (t0 >= TILEP_MCACHE_START)
        {
            mcache_entry *entry = mcache.get(t0);
            if (entry)
                tiles.send_mcache(entry, false, flag & TILE_FLAG_INVIS);
            else
            {
                tiles.json_write_comma();
                tiles.write_message("\"doll\":[[%d,%d]]", TILEP_MONS_UNKNOWN, TILE_Y);
                tiles.json_write_null("mcache");
            }
        }
        else if (get_tile_texture(t0) == TEX_PLAYER)
        {
            tiles.json_write_comma();
            tiles.write_message("\"doll\":[[%u,%d]]", (unsigned int) t0, TILE_Y);
            tiles.json_write_null("mcache");
        }
    }
    tiles.push_ui_layout("describe-monster", 1);
    popup->on_layout_pop([](){ tiles.pop_ui_layout(); });
#endif

    ui::run_layout(std::move(popup), done);

    return lastch;
}

static const char* xl_rank_names[] =
{
    "weakling",
    "amateur",
    "novice",
    "journeyman",
    "adept",
    "veteran",
    "master",
    "legendary"
};

static string _xl_rank_name(const int xl_rank)
{
    const string rank = xl_rank_names[xl_rank];

    return article_a(rank);
}

string short_ghost_description(const monster *mon, bool abbrev)
{
    ASSERT(mons_is_pghost(mon->type));

    const ghost_demon &ghost = *(mon->ghost);
    const char* rank = xl_rank_names[ghost_level_to_rank(ghost.xl)];

    string desc = make_stringf("%s %s %s", rank,
                               species::name(ghost.species).c_str(),
                               get_job_name(ghost.job));

    if (abbrev || strwidth(desc) > 40)
    {
        desc = make_stringf("%s %s%s",
                            rank,
                            species::get_abbrev(ghost.species),
                            get_job_abbrev(ghost.job));
    }

    return desc;
}

// Describes the current ghost's previous owner. The caller must
// prepend "The apparition of" or whatever and append any trailing
// punctuation that's wanted.
string get_ghost_description(const monster_info &mi, bool concise)
{
    ostringstream gstr;

    const species_type gspecies = mi.i_ghost.species;

    string title = mi.i_ghost.title;
#if TAG_MAJOR_VERSION == 34
    if (title.empty())
    {
        title = skill_title_by_rank(mi.i_ghost.best_skill,
                        mi.i_ghost.best_skill_rank,
                        gspecies,
                        get_species_def(gspecies).d,
                        get_species_def(gspecies).s,
                        get_species_def(gspecies).i,
                        mi.i_ghost.religion,
                        10 + mi.i_ghost.xl_rank * 27,
                        false);
    }
#endif

    gstr << mi.mname << " "
         << title
         << ", " << _xl_rank_name(mi.i_ghost.xl_rank) << " ";

    if (concise)
    {
        gstr << species::get_abbrev(gspecies)
             << get_job_abbrev(mi.i_ghost.job);
    }
    else
    {
        gstr << species::name(gspecies)
             << " "
             << get_job_name(mi.i_ghost.job);
    }

    if (mi.i_ghost.religion != GOD_NO_GOD)
    {
        gstr << " of "
             << god_name(mi.i_ghost.religion);
    }

    return gstr.str();
}

void describe_skill(skill_type skill)
{
    describe_info inf;
    inf.title = skill_name(skill);
    string spell_fail_details;
    inf.body << get_skill_description(skill, false, &spell_fail_details);
    tile_def tile = tile_def(tileidx_skill(skill, TRAINING_ENABLED));
    show_description(inf, &tile, spell_fail_details);
}

#ifdef USE_TILE_LOCAL // only used in tiles
string get_command_description(const command_type cmd, bool terse)
{
    string lookup = command_to_name(cmd);

    if (!terse)
        lookup += " verbose";

    string result = getLongDescription(lookup);
    if (result.empty())
    {
        if (!terse)
        {
            // Try for the terse description.
            result = get_command_description(cmd, true);
            if (!result.empty())
                return result + ".";
        }
        return command_to_name(cmd);
    }

    return result.substr(0, result.length() - 1);
}
#endif

static string _format_data_label(int value, bool show_sign, bool is_percent,
                                 int divisor = 0, int decimal_places = 0)
{
    const bool red = value < 0;

    if (divisor > 0)
    {
        float fvalue = (float)value / (float) divisor;
        const string fstring = (show_sign ? "%s%+." : "%s%.") +
                                to_string(decimal_places) + "f%s%s";

        return make_stringf(fstring.c_str(), red ? "<red>" : "",
                                             fvalue, is_percent ?  "%" : "",
                                             red ? "</red>" : "");
    }

    const char* fstring = show_sign ? "%s%+d%s%s" : "%s%d%s%s";
    return make_stringf(fstring, red ? "<red>" : "",
                                 value, is_percent ?  "%" : "",
                                 red ? "</red>" : "");
}

static void _maybe_note_armour_modifier(vector<vector<string>>& items,
                                        const Form& form,
                                        const int skill[3])
{
    int mult[3];
    for (int i = 0; i < 3; ++i)
        mult[i] = form.get_body_ac_mult(skill[i]);

    if (mult[0] == 0 && mult[1] == 0 && mult[2] == 0)
        return;

    const item_def *body_armour = you.equipment.get_first_slot_item(
        SLOT_BODY_ARMOUR, true);
    const int base_ac = body_armour ? you.base_ac_from(*body_armour, 100, false)
                                    : 0;

    int change[3];
    for (int i = 0; i < 3; ++i)
        change[i] = base_ac * mult[i] / 100;

    vector<string> labels;
    labels.push_back("Body Armour AC");

    for (int i = 0; i < 3; ++i)
    {
        if (mult[i] != 0)
        {
            labels.push_back(_format_data_label(change[i], true, false, 100, 1)
                             + " ("
                             + _format_data_label(mult[i], true, true)
                             + ")");
        }
        else
            labels.push_back("0");
    }

    items.push_back(labels);
}

static void _maybe_note_form_dice(vector<vector<string>>& items,
                                  function<dice_def(int)> func, string label,
                                  const int skill[3], const string suffix = "")
{
    dice_def data[3];
    for (int i = 0; i < 3; ++i)
        data[i] = func(skill[i]);

    // This parameter is never non-zero, so don't bother noting is.
    if (data[0].num == 0 && data[1].num == 0 && data[2].num == 0)
    return;

    vector<string> labels;
    labels.push_back(label);
    labels.push_back(make_stringf("%dd%d%s", data[0].num, data[0].size, suffix.c_str()));
    labels.push_back(make_stringf("%dd%d%s", data[1].num, data[1].size, suffix.c_str()));
    labels.push_back(make_stringf("%dd%d%s", data[2].num, data[2].size, suffix.c_str()));

    items.push_back(labels);
}

static void _maybe_note_airstrike_damage(vector<vector<string>>& items,
                                         const int skill[3])
{
    dice_def data[3][2];
    for (int i = 0; i < 3; ++i)
    {
        data[i][0] = player_airstrike_melee_damage(0, skill[i]);
        data[i][1] = player_airstrike_melee_damage(7, skill[i]);
    }

    vector<string> labels;
    labels.push_back("Airstrike Dmg");
    labels.push_back(make_stringf("(%d-%d)d%d", data[0][0].num, data[0][1].num, data[0][0].size));
    labels.push_back(make_stringf("(%d-%d)d%d", data[1][0].num, data[1][1].num, data[1][0].size));
    labels.push_back(make_stringf("(%d-%d)d%d", data[2][0].num, data[2][1].num, data[2][0].size));

    items.push_back(labels);
}

/**
 * Possibly add a column of data to the form properties table.
 *
 * @param items The list of table entries to append this property to.
 * @param func  A function that takes shapeshifting skill to return numerical
 *              values (ie: Form::get_base_unarmed_damage).
 * @param skill In order: [minimum, maximum, and current] shapeshifting skill
 *              for this form.
 * @param flat_factor A flat number to subtract from the return value of func.
 *                    (eg: so that "100%" HP can be converted into "+0%".)
 * @param is_percent Whether to add a percentage sign to each entry.
 * @param show_sign  Whether to show +/- in front of each entry.
 * @param divisor   A number to divide the return value of func by.
 * @param decimal_places How many decimal places to show for dividing numbers?
 */
static void _maybe_populate_form_table(vector<vector<string>>& items,
                                       function<int(int)> func, string label,
                                       const int skill[3],
                                       int flat_factor = 0, bool is_percent = false,
                                       bool show_sign = true,
                                       int divisor = 1, int decimal_places = 0)
{
    int data[3];
    // Collect the data values. (Apply the divisor immediately if we're doing
    // int division; otherwise, apply it in _format_data_label)
    for (int i = 0; i < 3; ++i)
        data[i] = (func(skill[i]) + flat_factor) / (decimal_places ? 1 : divisor);

    // This parameter is never non-zero, so don't bother noting is.
    if (data[0] == 0 && data[1] == 0 && data[2] == 0)
        return;

    vector<string> labels;
    labels.push_back(label);
    labels.push_back(_format_data_label(data[0], show_sign, is_percent, decimal_places ? divisor : 0, decimal_places));
    labels.push_back(_format_data_label(data[1], show_sign, is_percent, decimal_places ? divisor : 0, decimal_places));
    labels.push_back(_format_data_label(data[2], show_sign, is_percent, decimal_places ? divisor : 0, decimal_places));

    items.push_back(labels);
}

static void _desc_form_resist(TablePrinter& pr, mon_resist_flags resist, int amount)
{
    // Don't bother mentioning non-existant resists
    if (amount == 0)
        return;

    const int max = (resist == MR_RES_POISON || resist == MR_RES_ELEC || resist == MR_RES_CORR)
                        ? 1 : 3;
    const string desc = desc_resist(amount, max, amount == 3, false);
    pr.AddCell(_res_name(resist), desc, amount < 0 ? RED : LIGHTGREY);
}

static void _desc_form_val(TablePrinter& pr, string label, int val)
{
    if (val == 0)
        return;

    pr.AddCell(label, make_stringf("%+d", val).c_str(), val < 0 ? RED : LIGHTGREY);
}

static string _describe_talisman_form(transformation form_type)
{
    const Form* form = get_form(form_type);

    // First comes the big table of scaling values, at min, max and current
    // skill; we get values at the latter by passing -1 to the various form
    // methods.
    const int skill[3] = {form->min_skill, form->max_skill, -1};
    vector<vector<string>> items;

    items.push_back({" ", "Min", "Max", "Cur"});

    const int shapeshifting = you.skill(SK_SHAPESHIFTING, 10);
    const string skill_string = make_stringf("%d.%d", shapeshifting / 10, shapeshifting % 10);
    const string cur_skill = (shapeshifting < 10*form->min_skill ? make_stringf("<red>%s</red>", skill_string.c_str())
                             : (shapeshifting >= 10*form->max_skill ? make_stringf("[%d]", form->max_skill)
                             : skill_string));
    items.push_back({"Skill", to_string(skill[0]), to_string(skill[1]), cur_skill});

    _maybe_populate_form_table(items, bind(&Form::mult_hp, form, 100, true, placeholders::_1), "HP", skill, -100, true, true, 1);
    _maybe_populate_form_table(items, bind(&Form::get_base_unarmed_damage, form, false, placeholders::_1), "UC Base Dmg", skill, -3);
    _maybe_populate_form_table(items, bind(&Form::get_ac_bonus, form, placeholders::_1), "AC", skill, 0, false, true, 100, 1);
    _maybe_populate_form_table(items, bind(&Form::ev_bonus, form, placeholders::_1), "EV", skill, 0, false, true, 100, 1);
    _maybe_populate_form_table(items, bind(&Form::max_mp_bonus, form, placeholders::_1), "MP", skill);
    _maybe_populate_form_table(items, bind(&Form::slay_bonus, form, false, placeholders::_1), "Slay", skill);
    _maybe_populate_form_table(items, bind(&Form::regen_bonus, form, placeholders::_1), "Regen", skill, 0, false, true, 100, 2);
    _maybe_populate_form_table(items, bind(&Form::mp_regen_bonus, form, placeholders::_1), "MP Regen", skill, 0, false, true, 100, 2);
    _maybe_populate_form_table(items, bind(&Form::get_web_chance, form, placeholders::_1), "Ensnare Chance", skill, 0, true, false);
    _maybe_note_armour_modifier(items, *form, skill);

    _maybe_note_form_dice(items, bind(&Form::get_special_damage, form, false, placeholders::_1), form->special_dice_name, skill,
                          form_type == transformation::dragon && !species::is_draconian(you.species) ? " (x2)" : "");

    if (form_type == transformation::maw)
    {
        _maybe_populate_form_table(items, bind(&Form::get_aux_damage, form, false, placeholders::_1), "Bite Dmg", skill, 0, false, false);
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Devour Regen", skill, 0, false, true, 100, 2);
    }
    if (form_type == transformation::blade)
    {
        _maybe_populate_form_table(items, bind(&Form::get_aux_damage, form, false, placeholders::_1), "Blade Dmg", skill, 0, false, false);
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Parry SH", skill, 0, false, false);
    }
    if (form_type == transformation::hive)
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "# of Bees", skill, 0, false, false, 10, 1);
    if (form_type == transformation::sphinx)
        _maybe_note_airstrike_damage(items, skill);
    if (form_type == transformation::werewolf)
    {
        _maybe_populate_form_table(items, bind(&Form::get_werefury_kill_bonus, form, placeholders::_1), "+Slay/Kill", skill, 0, false, false, 10, 1);
        _maybe_populate_form_table(items, bind(&Form::get_takedown_multiplier, form, placeholders::_1), "Takedown Dmg", skill, 0, true, true);
        _maybe_populate_form_table(items, bind(&Form::get_howl_power, form, placeholders::_1), "Howl Power", skill, 0, false, false);
    }
    if (form_type == transformation::walking_scroll)
        _maybe_populate_form_table(items, bind(walking_scroll_skill_bonus, 10, placeholders::_1), "Spell Skill Boost", skill, 0, false, true, 10, 1);
    if (form_type == transformation::fortress_crab)
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Rust Breath Size", skill, 0, false, false);
    if (form_type == transformation::medusa)
    {
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Tendril targets", skill, 0, false, false, 10, 1);
        _maybe_populate_form_table(items, bind(&Form::get_effect_chance, form, placeholders::_1), "Petrify chance", skill, 0, true, false);
    }
    if (form_type == transformation::vampire)
    {
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Bat Swarm Recharge", skill, 0, true, false);
        _maybe_populate_form_table(items, bind(&Form::get_effect_chance, form, placeholders::_1), "Daze Power", skill, 0, false, false);
    }
    if (form_type == transformation::jademantle)
    {
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Crystal HP", skill, 0, false, false);
        _maybe_populate_form_table(items, bind(&Form::get_effect_chance, form, placeholders::_1), "Charge heal", skill, 0, false, false);
        _maybe_populate_form_table(items, bind(&Form::get_skill_bonus, form, placeholders::_1), "Elem skill", skill, 0, false, true, 10, 1);
    }
    if (form_type == transformation::hypnogecko)
    {
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Shed Tail HP", skill, 0, false, false);
        _maybe_populate_form_table(items, bind(&Form::get_effect_chance, form, placeholders::_1), "Distraction Stab Chance", skill, 0, true, true);
    }
    if (form_type == transformation::mistmane)
    {
        _maybe_populate_form_table(items, bind(&Form::get_effect_size, form, placeholders::_1), "Cloud range", skill, 0, false, false, 10, 1);
        _maybe_populate_form_table(items, bind(&Form::get_cloud_duration, form, placeholders::_1), "Cloud duration", skill, 0, true, false);
        _maybe_populate_form_table(items, bind(&Form::get_effect_chance, form, placeholders::_1), "Distill rate", skill, 0, true, false);
    }

    vector<int> column_width;

    // Determine size of each column (by being slightly wider than the largest entry in it).
    for (size_t i = 0; i < items.size(); ++i)
    {
        int max_size = -1;
        for (int j = 0; j < 4; ++j)
        {
            const int len = formatted_string::parse_string(items[i][j]).width();
            if (len > max_size)
                max_size = len;
        }

        // Enforce a minimum column size, but otherwise space just a little apart
        max_size = max(6, max_size + 3);

        if (i > 0)
            max_size += column_width[i - 1];
        column_width.push_back(max_size);
    }

    column_composer cols(items.size(), column_width);
    for (size_t i = 0; i < items.size(); ++i)
        for (int j = 0; j < 4; ++j)
            cols.add_formatted(i, items[i][j], false, -1, true, j == 3 ? WHITE : LIGHTGREY);

    // Actually output the table
    ostringstream description;

    description << string(60, '_') << "\n\n";

    vector<formatted_string> lines = cols.formatted_lines();
    description << lines[0].to_colour_string() << "\n";
    description << string(column_width.back(), '-') << "\n";
    description << lines[1].to_colour_string() << "\n";
    description << lines[2].to_colour_string() << "\n";
    description << "<white>" << lines[3].to_colour_string() << "<lightgrey>\n";

    if (form->holiness)
        description << "\nClass: " << uppercase_first(holiness_description(form->holiness));

    // Now add various one-off bits of (generally non-scaling) data after that
    TablePrinter pr(form_type == transformation::jademantle ? 2 : 4, 80);
    pr.AddRow();

    if (form->size != SIZE_CHARACTER)
        pr.AddCell("Size", uppercase_first(get_size_adj(form->size)));

    _desc_form_val(pr, "Str", form->str_mod);
    _desc_form_val(pr, "Int", form->int_mod);
    _desc_form_val(pr, "Dex", form->dex_mod);

    _desc_form_resist(pr, MR_RES_FIRE, form->res_fire());
    _desc_form_resist(pr, MR_RES_COLD, form->res_cold());

    // The player being nonliving implies poison immunity, but *not* negative
    // energy immunity.
    if (bool(form->holiness & (MH_NONLIVING | MH_UNDEAD)))
        _desc_form_resist(pr, MR_RES_POISON, 3);
    else
        _desc_form_resist(pr, MR_RES_POISON, form->res_pois());

    _desc_form_resist(pr, MR_RES_NEG, form->res_neg());
    _desc_form_resist(pr, MR_RES_ELEC, form->res_elec());
    _desc_form_resist(pr, MR_RES_CORR, form->res_corr());

    // Various ad hoc properties of individual forms
    if (form_type == transformation::statue)
    {
        pr.AddCell("Melee dmg", "+50%");
        pr.AddCell("EV", "-20%", RED);
    }
    else if (form_type == transformation::maw)
        pr.AddCell("Bite speed", "15 aut");
    else if (form_type == transformation::eel_hands)
        pr.AddCell("Elec chance", "50%");
    else if (form_type == transformation::blade)
        pr.AddCell("Aux chance", "60% (x2)");
    else if (form_type == transformation::death)
        pr.AddCell("Will", "+");
    else if (form_type == transformation::vampire)
        pr.AddCell("Stealth", "++");
    else if (form_type == transformation::spider
             || form_type == transformation::hypnogecko)
    {
        pr.AddCell("Stealth", "+");
    }
    else if (form_type == transformation::aqua)
        pr.AddCell("Reach", "+2");
    else if (form_type == transformation::sphinx)
    {
        if (you.has_mutation(MUT_NO_ARMOUR))
            pr.AddCell("Barding", "Banned", RED);
        else
            pr.AddCell("Barding", "Yes");
        pr.AddCell("Will", "+");
    }
    else if (form_type == transformation::werewolf)
    {
        pr.AddCell("Will", "-", RED);
        pr.AddCell("Claws", "3");
    }
    else if (form_type == transformation::walking_scroll
             || form_type == transformation::flux)
    {
        pr.AddCell("Melee damage", "-50%", RED);
    }
    else if (form_type == transformation::fortress_crab)
        pr.AddCell("Armour egos", "x2");
    else if (form_type == transformation::vision
             && !you.has_mutation(MUT_DAYSTALKER))
    {
        pr.AddCell("LoS", "+1");
    }
    else if (form_type == transformation::jademantle)
        pr.AddCell("Non-elemental magic skill", "-33%", RED);

    if (form_type == transformation::vampire || form_type == transformation::sphinx
        || form_type == transformation::vision)
    {
        pr.AddCell("SInv", "+");
    }

    // Don't output extra blank lines if there's no content.
    if (pr.NumCells() > 0)
    {
        description << "\n";
        pr.Print(description);
    }

    // Melding info
    string meld_desc = form->melding_description(true);
    if (!meld_desc.empty())
        description << "\nMelds: " << meld_desc << "\n";

    // Mutation suppression info
    vector<string> changes;
    if (form->changes_anatomy)
        changes.emplace_back("Anatomy");
    if (form->changes_substance)
        changes.emplace_back("Substance");
    if (form->has_blood == FC_FORBID)
        changes.emplace_back("Blood");
    if (form->has_bones == FC_FORBID)
        changes.emplace_back("Bones");
    if (form_type == transformation::eel_hands)
        changes.emplace_back("Hands");

    if (!changes.empty())
    {
        description << "\nMutations Suppressed: "
                    << comma_separated_line(changes.begin(), changes.end(), ", ")
                    << "\n";
    }

    description << string(60, '_') << "\n";

    return description.str();
}

static string _describe_talisman(const item_def &item, bool verbose)
{
    ostringstream description;

    if (verbose && !is_useless_item(item, false) && item.sub_type != TALISMAN_PROTEAN)
        description << "\n" << _describe_talisman_form(form_for_talisman(item));

    // Artefact properties.
    string art_desc = _artefact_descrip(item);
    if (!art_desc.empty())
        description << "\n" << art_desc << "\n";

    if (verbose)
    {
        string desc;
        _append_skill_needed(desc, item, false, "   ");
        description << desc;

        if (is_useless_item(item, false))
            _uselessness_desc(description, item);
        else if (item.sub_type != TALISMAN_PROTEAN)
        {
            if (crawl_state.need_save && item.is_identified())
                description << _equipment_property_change(item);
        }
    }

    return description.str();
}

/**
 * Provide auto-generated information about the given cloud type. Describe
 * opacity & related factors.
 *
 * @param cloud_type        The cloud_type in question.
 * @return e.g. "\nThis cloud is opaque; one tile will not block vision, but
 *      multiple will. \n\nClouds of this kind the player makes will vanish very
 *      quickly once outside the player's sight."
 */
string extra_cloud_info(cloud_type cloud_type)
{
    const bool opaque = is_opaque_cloud(cloud_type);
    const string opacity_info = !opaque ? "" :
        "\nThis cloud is opaque; one tile will not block vision, but "
        "multiple will.\n";
    const string vanish_info
        = make_stringf("\nClouds of this kind an adventurer makes will vanish"
                       " %s once outside their sight.\n",
                       opaque ? "quickly" : "almost instantly");
    return opacity_info + vanish_info;
}

string player_species_name()
{
    if (you_worship(GOD_BEOGH))
        return species::orc_name(you.species);
    return species::name(you.species);
}
