/**
 * @file
 * @brief Classes tracking player stashes
**/

#include "AppHdr.h"

#include "stash.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

#include "chardump.h"
#include "clua.h"
#include "cluautil.h"
#include "command.h"
#include "coordit.h"
#include "corpse.h"
#include "describe.h"
#include "describe-spells.h"
#include "directn.h"
#include "env.h"
#include "files.h"
#include "feature.h"
#include "god-passive.h"
#include "hints.h"
#include "invent.h"
#include "item-prop.h"
#include "item-status-flag-type.h"
#include "items.h"
#include "libutil.h" // map_find
#include "makeitem.h"
#include "menu.h"
#include "message.h"
#include "notes.h"
#include "output.h"
#include "prompt.h"
#include "religion.h"
#include "spl-book.h"
#include "state.h"
#include "stringutil.h"
#include "syscalls.h"
#include "terrain.h"
#include "tilepick.h"
#include "traps.h"
#include "travel.h"
#include "unicode.h"
#include "unwind.h"
#include "viewmap.h"

// Global
StashTracker StashTrack;

string userdef_annotate_item(const char *s, const item_def *item)
{
    lua_stack_cleaner cleaner(clua);
    clua_push_item(clua, const_cast<item_def*>(item));
    if (!clua.callfn(s, 1, 1) && !clua.error.empty())
        ui::error(make_stringf("Lua error: %s", clua.error.c_str()));
    string ann;
    if (lua_isstring(clua, -1))
        ann = luaL_checkstring(clua, -1);
    return ann;
}

string stash_annotate_item(const char *s, const item_def *item)
{
    // the special-casing of gold here is for the sake of gozag players in
    // extreme circumstances. It does mean that custom annotation code can't
    // do anything with gold, but I'm not sure why you'd want to.
    string text = item->base_type == OBJ_GOLD
                            ? "{gold}" : userdef_annotate_item(s, item);

    if (item->has_spells())
    {
        formatted_string fs;
        describe_spellset(item_spellset(*item), item, fs);
        text += "\n";
        text += fs.tostring();
    }

    // Include singular form (slice of pizza vs slices of pizza).
    if (item->quantity > 1)
    {
        text += " {";
        text += item->name(DESC_QUALNAME);
        text += "}";
    }

    // note that we can't add this in stash.lua (where most other annotations
    // are added) because that is shared between stash search annotations and
    // autopickup configuration annotations, and annotating an item based on
    // item_needs_autopickup while trying to decide if the item needs to be
    // autopickedup leads to infinite recursion
    if (Options.autopickup_search && item_needs_autopickup(*item))
        text += " {autopickup}";

    return text;
}

bool is_stash(const coord_def& c)
{
    LevelStashes *ls = StashTrack.find_current_level();
    return ls && ls->find_stash(c);
}

string get_stash_desc(const coord_def& c)
{
    LevelStashes *ls = StashTrack.find_current_level();
    if (ls)
    {
        Stash *s = ls->find_stash(c);
        if (s)
        {
            const string desc = s->description();
            if (!desc.empty())
                return "[Stash: " + desc + "]";
        }
    }
    return "";
}

void describe_stash(const coord_def& c)
{
    string desc = get_stash_desc(c);
    if (!desc.empty())
        mprf(MSGCH_EXAMINE_FILTER, "%s", desc.c_str());
}

vector<item_def> Stash::get_items() const
{
    return items;
}

void Stash::populate_map_cell_with_item(map_cell& cell)
{
    if (items.empty())
        return;

    cell.set_item(items[0]);

    // Corpses aren't important enough to list as being 'beneath' anything.
    // (Don't waste the player's time examining piles to see purely decorative items.)
    if (items[0].base_type == OBJ_CORPSES)
        return;

    // Staircases hide drawing items on their tile, so we need to use stack
    // indicators that consider the top item to also be buried.
    const bool top_hidden = feat_is_stair(cell.feat());
    if (top_hidden)
    {
        if (has_artefact)
            cell.flags |= MAP_MORE_ITEMS_ARTEFACT;
        else if (has_special)
            cell.flags |= MAP_MORE_ITEMS_GOOD;
        else
            cell.flags |= MAP_MORE_ITEMS;
    }
    else if (items.size() > 1 && items[1].base_type != OBJ_CORPSES)
    {
        if (artefact_in_stack)
            cell.flags |= MAP_MORE_ITEMS_ARTEFACT;
        else if (special_in_stack)
            cell.flags |= MAP_MORE_ITEMS_GOOD;
        else
            cell.flags |= MAP_MORE_ITEMS;
    }
}

vector<item_def> item_list_in_stash(const coord_def& pos)
{
    vector<item_def> ret;

    LevelStashes *ls = StashTrack.find_current_level();
    if (ls)
    {
        Stash *s = ls->find_stash(pos);
        if (s)
            ret = s->get_items();
    }

    return ret;
}

void populate_map_cell_with_item(const coord_def& c, map_cell& cell)
{
    LevelStashes *ls = StashTrack.find_current_level();
    if (ls)
    {
        Stash *s = ls->find_stash(c);
        if (s)
            s->populate_map_cell_with_item(cell);
    }
}

static void _fully_identify_item(item_def *item)
{
    if (!item || !item->defined())
        return;

    identify_item(*item);
}

// ----------------------------------------------------------------------
// Stash
// ----------------------------------------------------------------------

Stash::Stash(coord_def pos_) : items()
{
    pos = pos_;
}

bool Stash::are_items_same(const item_def &a, const item_def &b, bool exact)
{
    const bool same = a.is_type(b.base_type, b.sub_type)
        // Ignore Gozag's gold flag.
        && (a.plus == b.plus || a.base_type == OBJ_GOLD && !exact)
        && a.plus2 == b.plus2
        && a.special == b.special
        && a.get_colour() == b.get_colour() // ????????
        && a.flags == b.flags
        && a.quantity == b.quantity;

    return same
           || (!exact && a.base_type == b.base_type
               && a.base_type == OBJ_CORPSES
               && a.plus == b.plus);
}

bool Stash::unvisited() const
{
    return !visited;
}

bool Stash::pickup_eligible() const
{
    for (const item_def &item : items)
        if (item_needs_autopickup(item))
            return true;

    return false;
}

bool Stash::needs_stop() const
{
    for (const item_def &item : items)
        if (!item_needs_autopickup(item))
            return true;

    return false;
}

static bool _grid_has_perceived_item(const coord_def& pos)
{
    return you.visible_igrd(pos) != NON_ITEM;
}

static bool _grid_is_interesting(const coord_def& pos)
{
    const auto feat = env.grid(pos);
    if (feat_is_staircase(feat)
       || feat_is_escape_hatch(feat)
       || feat_is_runed(feat)
       || (is_notable_terrain(feat)
            // Count shops as boring features, because they are
            // handled separately.
            && feat != DNGN_ENTER_SHOP))
    {
        return true;
    }

    if (!feat_is_trap(feat))
        return false;

    // Certain traps we want to put in stashes, since they help navigate
    // within or across levels, or can be used tactically (alarm), or might
    // release goodies (plate).
    return feat == DNGN_TRAP_PLATE
        || feat == DNGN_TRAP_DISPERSAL
        || feat == DNGN_TRAP_TELEPORT
        || feat == DNGN_TRAP_TELEPORT_PERMANENT
        || feat == DNGN_PASSAGE_OF_GOLUBRIA
        || feat == DNGN_TRAP_ALARM
        || feat == DNGN_TRAP_SHAFT;
}

static bool _item_is_interesting(const item_def& item)
{
    return item.flags & ISFLAG_COSMETIC_MASK
            || item.base_type == OBJ_TALISMANS
            || item.base_type == OBJ_STAVES;
}

static int _item_sort_score(const item_def& item)
{
    int score = 10;
    if (is_useless_item(item))
        return 0;
    if (item_needs_autopickup(item))
        score += 1000;
    // Prefer to show the runes/orb on top.
    if (item.is_critical())
        score += 2000;
    if (item.base_type == OBJ_GEMS)
        score += 200;
    if (is_artefact(item))
        score += 100;
    if (_item_is_interesting(item))
        score += 10;
    // Gold is usually on autopickup, but less interesting than anything else that is.
    if (item.base_type == OBJ_GOLD)
        score -= 10;

    return score;
}

void Stash::update_features()
{
    feat = DNGN_FLOOR;
    feat_desc = "";
    if (_grid_is_interesting(pos))
    {
        feat = env.grid(pos);
        feat_desc = feature_description_at(pos, false, DESC_A);
    }
}

void Stash::update_items()
{
    int previous_size = items.size();

    // Zap existing items
    items.clear();
    has_special = false;
    has_artefact = false;
    special_in_stack = false;
    artefact_in_stack = false;

    if (!_grid_has_perceived_item(pos))
    {
        visited = true;
        return;
    }

    // Squares are big, whole piles of loot can be seen on each,
    // so let's update them.

    // There's something on this square. Take a squint at it.
    item_def *pitem = &env.item[you.visible_igrd(pos)];
    hints_first_item(*pitem);

    // Now, grab all items on that square and fill our vector
    vector<item_def*> item_refs;
    for (stack_iterator si(pos, true); si; ++si)
    {
        ash_id_item(*si);
        maybe_identify_base_type(*si);
        lucky_upgrade_item(*si);
        item_refs.push_back(&*si);
    }

    // Find the item with the highest score to bring to the front of the stash.
    int highest_score = INT_MIN;
    item_def* best_item = nullptr;
    for (item_def* item : item_refs)
    {
        const int score = _item_sort_score(*item);
        if (score > highest_score)
        {
            highest_score = score;
            best_item = item;
        }
    }

    // Then add them all to the stash
    add_item(*best_item);
    for (item_def* item : item_refs)
    {
        if (item != best_item)
            add_item(*item);
    }

    int current_size = items.size();
    for (size_t i = 0; i < items.size(); ++i)
    {
        const item_def& item = items[i];

        if (!special_in_stack
            && _item_is_interesting(item)
            && !is_useless_item(item))
        {
            has_special = true;
            if (i > 0)
                special_in_stack = true;
        }

        if (!artefact_in_stack
            && item.flags & ISFLAG_ARTEFACT_MASK && !is_useless_item(item))
        {
            has_artefact = true;
            if (i > 0)
                artefact_in_stack = true;
        }
    }

    const bool stack_greed      =  current_size > 1
                                && (Options.explore_greedy_visit & EG_STACK);
    const bool glowing_greed    =  has_special
                                && (Options.explore_greedy_visit & EG_GLOWING);
    const bool artefact_greed   = has_artefact
                                && (Options.explore_greedy_visit & EG_ARTEFACT);

    visited = pos == you.pos()
              || !(stack_greed || glowing_greed || artefact_greed)
              || current_size <= previous_size && visited;
}

// Returns the item name for a given item, with any appropriate
// stash-tracking pre/suffixes.
string Stash::stash_item_name(const item_def &item)
{
    string name;
    if (in_inventory(item))
    {
        name = item.name(DESC_INVENTORY_EQUIP); // add `(worn)`, etc
        // use [] to match with the location info
        name.insert(0, "[carried] ");
        return name;
    }
    else
        name = item.name(DESC_A);


    if (!is_rottable(item) || item.stash_freshness > 0)
        return name;

    if (mons_has_skeleton(item.mon_type))
        return name + " (skeletalised by now)";
    return name + " (gone by now)";
}

string Stash::description() const
{
    if (items.empty())
        return "";

    const item_def &item = items[0];
    string desc = stash_item_name(item);

    size_t sz = items.size();
    if (sz > 1)
    {
        char additionals[50];
        snprintf(additionals, sizeof additionals,
                " (...%u)",
                 (unsigned int) (sz - 1));
        desc += additionals;
    }
    return desc;
}

string Stash::feature_description() const
{
    return feat_desc;
}

vector<stash_search_result> Stash::matches_search(
    const string &prefix, const base_pattern &search) const
{
    vector<stash_search_result> results;
    if (empty())
        return results;

    for (const item_def &item : items)
    {
        if (item.flags & ISFLAG_UNOBTAINABLE)
            continue;

        const string s   = stash_item_name(item);
        const string ann = stash_annotate_item(STASH_LUA_SEARCH_ANNOTATE, &item);
        string haystack = prefix + " " + ann + " " + s;
        if (is_dumpable_artefact(item))
            haystack += " " + chardump_desc(item);
        if (search.matches(haystack))
        {
            stash_search_result res;
            res.match_type = MATCH_ITEM;
            res.match = s;
            res.primary_sort = item.name(DESC_QUALNAME);
            res.item = item;
            results.push_back(res);
        }
    }

    if (feat != DNGN_FLOOR)
    {
        const string fdesc = feature_description();
        if (!fdesc.empty() && search.matches(prefix + " " + fdesc + " feature"))
        {
            stash_search_result res;
            res.match_type = MATCH_FEATURE;
            res.match = fdesc;
            res.primary_sort = fdesc;
            res.feat = feat;
            results.push_back(res);
        }
    }

    for (auto &res : results)
        res.pos.pos = pos;

    return results;
}

void Stash::_update_corpses(int rot_time)
{
    for (int i = items.size() - 1; i >= 0; i--)
    {
        item_def &item = items[i];

        if (!is_rottable(item) || item.stash_freshness <= 0)
            continue;

        int new_rot = static_cast<int>(item.stash_freshness) - rot_time;

        if (new_rot <= 0 && !mons_has_skeleton(item.mon_type))
        {
            items.erase(items.begin() + i);
            continue;
        }
        item.stash_freshness = static_cast<short>(new_rot);
    }
}

void Stash::_update_identification()
{
    for (int i = items.size() - 1; i >= 0; i--)
    {
        ash_id_item(items[i]);
        maybe_identify_base_type(items[i]);
    }
}

void Stash::add_item(item_def &item, bool add_to_front)
{
    if (is_rottable(item))
        StashTrack.update_corpses();

    if (add_to_front)
        items.insert(items.begin(), item);
    else
        items.push_back(item);

    seen_item(item);

    if (!is_rottable(item))
        return;

    // item.freshness remains unchanged in the stash, to show how fresh it
    // was when last seen. It's stash_freshness that's decayed over time.
    item_def &it = add_to_front ? items.front() : items.back();
    it.stash_freshness     = it.freshness;
}

void Stash::write(FILE *f, coord_def refpos, string place, bool identify) const
{
    if (items.empty() && visited)
        return;

    no_notes nx;

    fprintf(f, "(%d, %d%s%s)\n", pos.x - refpos.x, pos.y - refpos.y,
            place.empty() ? "" : ", ", OUTS(place));

    for (int i = 0; i < (int) items.size(); ++i)
    {
        item_def item = items[i];

        if (identify)
            _fully_identify_item(&item);

        string s = stash_item_name(item);

        string ann = userdef_annotate_item(STASH_LUA_DUMP_ANNOTATE, &item);

        if (!ann.empty())
        {
            trim_string(ann);
            ann = " " + ann;
        }

        fprintf(f, "  %s%s%s\n", OUTS(s), OUTS(ann),
            (!visited && (items.size() > 1 || i) ? " (still there?)" : ""));

        if (is_dumpable_artefact(item))
        {
            string desc = chardump_desc(item);

            // Kill leading and trailing whitespace
            desc.erase(desc.find_last_not_of(" \n\t") + 1);
            desc.erase(0, desc.find_first_not_of(" \n\t"));
            // If string is not-empty, pad out to a neat indent
            if (!desc.empty())
            {
                // Walk backwards and prepend indenting spaces to \n characters.
                for (int j = desc.length() - 1; j >= 0; --j)
                    if (desc[j] == '\n')
                        desc.insert(j + 1, " ");

                fprintf(f, "    %s\n", OUTS(desc));
            }
        }
    }

    if (items.size() <= 1 && !visited)
        fprintf(f, "  (unseen)\n");
}

void Stash::save(writer& outf) const
{
    // How many items on this square?
    marshallShort(outf, (short) items.size());

    marshallByte(outf, pos.x);
    marshallByte(outf, pos.y);

    marshallByte(outf, feat);

    marshallString(outf, feat_desc);

    uint8_t flags = (visited             << 0)
                    + (special_in_stack  << 1)
                    + (artefact_in_stack << 2)
                    + (has_special       << 3)
                    + (has_artefact      << 4);
    marshallByte(outf, flags);

    // And dump the items individually. We don't bother saving fields we're
    // not interested in (and don't anticipate being interested in).
    for (const item_def &item : items)
        marshallItem(outf, item, true);
}

void Stash::load(reader& inf)
{
    // How many items?
    int count = unmarshallShort(inf);

    pos.x = unmarshallByte(inf);
    pos.y = unmarshallByte(inf);

    feat =  static_cast<dungeon_feature_type>(unmarshallUByte(inf));

#if TAG_MAJOR_VERSION == 34
    if (inf.getMinorVersion() < TAG_MINOR_NO_TRAP_DEF)
        unmarshallUByte(inf);
#endif
    feat_desc = unmarshallString(inf);

    uint8_t flags = unmarshallUByte(inf);
    visited           = (flags & (1 << 0)) != 0;
    special_in_stack  = (flags & (1 << 1)) != 0;
    artefact_in_stack = (flags & (1 << 2)) != 0;
    has_special       = (flags & (1 << 3)) != 0;
    has_artefact      = (flags & (1 << 4)) != 0;

    // Zap out item vector, in case it's in use (however unlikely)
    items.clear();
    // Read in the items
    for (int i = 0; i < count; ++i)
    {
        item_def item;
        unmarshallItem(inf, item);

        items.push_back(item);
    }
}

ShopInfo::ShopInfo(const shop_struct& shop_)
    : shop(shop_)
{
}

string ShopInfo::shop_item_name(const item_def &it) const
{
    return make_stringf("%s%s (%d gold)",
                        Stash::stash_item_name(it).c_str(),
                        shop_item_unknown(it) ? " (unknown)" : "",
                        item_price(it, shop));
}

string ShopInfo::shop_item_desc(const item_def &it) const
{
    string desc;

    item_def& item(const_cast<item_def&>(it));
    unwind_var<iflags_t>(item.flags);

    if (shoptype_identifies_stock(shop.type))
        item.flags |= ISFLAG_IDENTIFIED;

    if (is_dumpable_artefact(item))
    {
        desc = chardump_desc(item);
        trim_string(desc);

        // Walk backwards and prepend indenting spaces to \n characters
        for (int i = desc.length() - 1; i >= 0; --i)
            if (desc[i] == '\n')
                desc.insert(i + 1, " ");
    }

    return desc;
}

void ShopInfo::show_menu(const level_pos& pos) const
{
    if (!is_visited())
        return;
    // ShopMenu shouldn't actually modify the shop, since it only does so if
    // you buy something.
    ::shop(const_cast<shop_struct&>(shop), pos);
}

vector<stash_search_result> ShopInfo::matches_search(
    const string &prefix, const base_pattern &search) const
{
    vector<stash_search_result> results;

    no_notes nx;

    const string shoptitle = shop_name(shop) + (shop.stock.empty() ? "*" : "");
    if (search.matches(shoptitle + " " + prefix + " {shop}"))
    {
        stash_search_result res;
        res.match = shoptitle;
        res.primary_sort = shoptitle;
        res.match_type = MATCH_SHOP;
        res.shop = this;
        res.pos.pos = shop.pos;
        results.push_back(res);
        // if the player is just searching for shops, don't show contents
        if (search.matches(prefix + " {shop}")
            && search.tostring() != "." && search.tostring() != "..")
        {
            return results;
        }
    }

    for (const item_def &item : shop.stock)
    {
        const string sname = shop_item_name(item);
        const string ann   = stash_annotate_item(STASH_LUA_SEARCH_ANNOTATE,
                                                 &item);

        string text = prefix + " " + ann + " " + sname + " {" + shoptitle + "}"
                      + shop_item_desc(item);
        if (search.matches(text))
        {
            stash_search_result res;
            res.match_type = MATCH_ITEM;
            res.match = sname;
            res.primary_sort = item.name(DESC_QUALNAME);
            res.item = item;
            res.pos.pos = shop.pos;
            results.push_back(res);
        }
    }

    return results;
}

void ShopInfo::write(FILE *f, bool identify) const
{
    no_notes nx;
    fprintf(f, "[Shop] %s\n", OUTS(shop_name(shop)));
    if (!shop.stock.empty())
    {
        for (item_def item : shop.stock) // intentional copy
        {
            if (identify)
                _fully_identify_item(&item);

            fprintf(f, "  %s\n", OUTS(shop_item_name(item)));
            string desc = shop_item_desc(item);
            if (!desc.empty())
                fprintf(f, "    %s\n", OUTS(desc));
        }
    }
    else
        fprintf(f, "  (Shop contents are unknown)\n");
}

LevelStashes::LevelStashes()
    : m_place(level_id::current()),
      m_stashes(),
      m_shops()
{
}

level_id LevelStashes::where() const
{
    return m_place;
}

Stash *LevelStashes::find_stash(coord_def c)
{
    return map_find(m_stashes, c);
}

const Stash *LevelStashes::find_stash(coord_def c) const
{
    return map_find(m_stashes, c);
}

const ShopInfo *LevelStashes::find_shop(const coord_def& c) const
{
    for (const ShopInfo &shop : m_shops)
        if (shop.is_at(c))
            return &shop;

    return nullptr;
}

bool LevelStashes::shop_needs_visit(const coord_def& c) const
{
    const ShopInfo *shop = find_shop(c);
    return shop && !shop->is_visited();
}

bool LevelStashes::needs_visit(const coord_def& c, bool autopickup,
                              bool visit_shops) const
{
    const Stash *s = find_stash(c);
    if (s && (s->unvisited()
              || autopickup && s->pickup_eligible()))
    {
        return true;
    }
    return visit_shops && shop_needs_visit(c);
}

bool LevelStashes::needs_stop(const coord_def &c) const
{
    const Stash *s = find_stash(c);
    return s && s->unvisited() && s->needs_stop();
}

ShopInfo &LevelStashes::get_shop(const coord_def& c)
{
    for (ShopInfo &shop : m_shops)
        if (shop.is_at(c))
            return shop;

    shop_struct shop = *shop_at(c);
    shop.stock.clear(); // You can't see it from afar.
    m_shops.emplace_back(shop);
    return m_shops.back();
}

void LevelStashes::update_feature_stash(coord_def pos)
{
    const dungeon_feature_type feat = env.grid(pos);
    if (feat == DNGN_ENTER_SHOP)
        get_shop(pos);

    Stash* s = find_stash(pos);
    if (s)
    {
        s->update_features();
        if (s->empty())
            kill_stash(*s);
        return;
    }
    if (_grid_is_interesting(pos))
    {
        s = &m_stashes[pos];
        s->pos = pos;
        s->update_features();
    }
}

void LevelStashes::update_item_stash(coord_def pos)
{
    Stash* s = find_stash(pos);
    if (s)
    {
        s->update_items();
        if (s->empty())
            kill_stash(*s);
        return;
    }
    if (_grid_has_perceived_item(pos))
    {
        s = &m_stashes[pos];
        s->pos = pos;
        s->update_items();
    }
}

void LevelStashes::move_stash(const coord_def& from, const coord_def& to)
{
    ASSERT(from != to);

    Stash *s = find_stash(from);
    if (!s)
        return;

    coord_def old_pos = s->pos;
    s->pos = to;
    m_stashes[s->pos] = *s;
    m_stashes.erase(old_pos);
}

// Removes a Stash from the level.
void LevelStashes::kill_stash(const Stash &s)
{
    m_stashes.erase(s.pos);
}

bool LevelStashes::is_current() const
{
    return m_place == level_id::current();
}

string LevelStashes::level_name() const
{
    return m_place.describe(true, true);
}

string LevelStashes::short_level_name() const
{
    return m_place.describe();
}

void LevelStashes::_waypoint_search(
        int n,
        vector<stash_search_result> &results) const
{
    level_pos waypoint = travel_cache.get_waypoint(n);
    if (!waypoint.is_valid() || waypoint.id != m_place)
        return;
    const Stash* stash = find_stash(waypoint.pos);
    if (!stash)
        return;
    vector<stash_search_result> new_results =
        stash->matches_search("", text_pattern(".*"));
    for (auto &res : new_results)
    {
        res.pos.id = m_place;
        results.push_back(res);
    }
}

void LevelStashes::get_matching_stashes(
        const base_pattern &search,
        vector<stash_search_result> &results) const
{
    string lplace = "{" + m_place.describe() + "}";

    // a single digit or * means we're searching for waypoints' content.
    const string s = search.tostring();
    if (s == "*")
    {
        for (int i = 0; i < TRAVEL_WAYPOINT_COUNT; ++i)
            _waypoint_search(i, results);
        return;
    }
    else if (s.size() == 1 && s[0] >= '0' && s[0] <= '9')
    {
        _waypoint_search(s[0] - '0', results);
        return;
    }

    for (const auto &entry : m_stashes)
    {
        vector<stash_search_result> new_results =
            entry.second.matches_search(lplace, search);
        for (auto &res : new_results)
        {
            res.pos.id = m_place;
            results.push_back(res);
        }
    }

    for (const ShopInfo &shop : m_shops)
    {
        vector<stash_search_result> new_results =
            shop.matches_search(lplace, search);
        for (auto &res : new_results)
        {
            res.pos.id = m_place;
            results.push_back(res);
        }
    }
}

void LevelStashes::_update_corpses(int rot_time)
{
    for (auto &entry : m_stashes)
        entry.second._update_corpses(rot_time);
}

void LevelStashes::_update_identification()
{
    for (auto &entry : m_stashes)
        entry.second._update_identification();
}

void LevelStashes::write(FILE *f, bool identify) const
{
    if (!has_stashes())
        return;

    // very unlikely level names will be localized, but hey
    fprintf(f, "%s\n", OUTS(level_name()));

    for (const ShopInfo &shop : m_shops)
        shop.write(f, identify);

    if (m_stashes.size())
    {
        const Stash &s = m_stashes.begin()->second;
        string levname = short_level_name();
        for (const auto &entry : m_stashes)
            entry.second.write(f, s.pos, levname, identify);
    }
    fprintf(f, "\n");
}

void LevelStashes::save(writer& outf) const
{
    // How many stashes on this level?
    marshallShort(outf, (short) m_stashes.size());

    m_place.save(outf);

    // And write the individual stashes
    for (const auto &entry : m_stashes)
        entry.second.save(outf);

    marshallShort(outf, (short) m_shops.size());
    for (const ShopInfo &shop : m_shops)
        shop.save(outf);
}

void LevelStashes::load(reader& inf)
{
    int size = unmarshallShort(inf);

    m_place.load(inf);

    m_stashes.clear();
    for (int i = 0; i < size; ++i)
    {
        Stash s;
        s.load(inf);
        if (!s.empty())
            m_stashes[s.pos] = s;
    }

    m_shops.clear();
    int shopc = unmarshallShort(inf);
    for (int i = 0; i < shopc; ++i)
    {
        m_shops.emplace_back();
        m_shops.back().load(inf);
    }
}

void LevelStashes::remove_shop(const coord_def& c)
{
    for (unsigned i = 0; i < m_shops.size(); ++i)
        if (m_shops[i].is_at(c))
        {
            m_shops.erase(m_shops.begin() + i);
            return;
        }
}

LevelStashes &StashTracker::get_current_level()
{
    if (!cached_current_level
        || cached_current_level->where() != level_id::current())
    {
        if (cached_current_level && !cached_current_level->has_stashes())
            levels.erase(cached_current_level->where());
        cached_current_level = &levels[level_id::current()];
    }
    return *cached_current_level;
}

LevelStashes *StashTracker::find_level(const level_id &id)
{
    return map_find(levels, id);
}

LevelStashes *StashTracker::find_current_level()
{
    return find_level(level_id::current());
}

void StashTracker::update_feature_stash(coord_def pos)
{
    LevelStashes& lev = get_current_level();
    lev.update_feature_stash(pos);
}

void StashTracker::update_item_stash(coord_def pos)
{
    LevelStashes& lev = get_current_level();
    lev.update_item_stash(pos);
}

void StashTracker::move_stash(const coord_def& from, const coord_def& to)
{
    if (LevelStashes *lev = find_current_level())
        lev->move_stash(from, to);
}

void StashTracker::kill_stash(coord_def pos)
{
    if (LevelStashes* lev = find_current_level())
        lev->kill_stash(pos);
}

void StashTracker::remove_level(const level_id &place)
{
    if (cached_current_level && cached_current_level->where() == place)
        cached_current_level = nullptr;
    levels.erase(place);
}

void StashTracker::dump(const char *filename, bool identify) const
{
    FILE *outf = fopen_u(filename, "w");
    if (outf)
    {
        write(outf, identify);
        fclose(outf);
    }
}

void StashTracker::write(FILE *f, bool identify) const
{
    size_t level_count = 0;
    for (const auto& entry : levels)
    {
        if (entry.second.has_stashes())
            ++level_count;
    }

    fprintf(f, "%s\n\n", OUTS(you.your_name));
    if (!level_count)
        fprintf(f, "  You have no stashes.\n");
    else
    {
        for (const auto& entry : levels)
        {
            if (entry.second.has_stashes())
                entry.second.write(f, identify);
        }
    }
}

void StashTracker::save(writer& outf) const
{
    size_t level_count = 0;
    for (const auto& entry : levels)
    {
        if (entry.second.has_stashes())
            ++level_count;
    }

    // Time of last corpse update.
    marshallInt(outf, last_corpse_update);

    // How many levels have we?
    marshallShort(outf, (short)level_count);

    // And ask each level to write itself to the tag
    for (const auto& entry : levels)
    {
        if (entry.second.has_stashes())
            entry.second.save(outf);
    }
}

void StashTracker::load(reader& inf)
{
    // Time of last corpse update.
    last_corpse_update = unmarshallInt(inf);

    int count = unmarshallShort(inf);

    levels.clear();
    for (int i = 0; i < count; ++i)
    {
        LevelStashes st;
        st.load(inf);
        if (st.has_stashes())
            levels[st.where()] = st;
    }
}

#define SEARCH_SPAM_THRESHOLD 400
static string lastsearch;
static input_history search_history(15);

string StashTracker::stash_search_prompt()
{
    vector<string> opts;
    if (!lastsearch.empty())
    {
        const string disp = replace_all(lastsearch, "<", "<<");
        opts.push_back(
            make_stringf("Enter for \"%s\"", disp.c_str()));
    }
    if (lastsearch != ".")
        opts.emplace_back("? for help");

    string prompt_qual =
        comma_separated_line(opts.begin(), opts.end(), ", or ", ", or ");

    if (!prompt_qual.empty())
        prompt_qual = " [" + prompt_qual + "]";

    return make_stringf("Search for what%s? ", prompt_qual.c_str());
}

void StashTracker::remove_shop(const level_pos &pos)
{
    LevelStashes *lev = find_level(pos.id);
    if (lev)
        lev->remove_shop(pos.pos);
}

class stash_search_reader : public line_reader
{
public:
    stash_search_reader(char *buf, size_t sz,
                        int wcol = get_number_of_cols())
        : line_reader(buf, sz, wcol)
    {
        set_input_history(&search_history);
#ifdef USE_TILE_WEB
        tag = "stash_search";
#endif
    }
protected:
    int process_key(int ch) override
    {
        if (ch == '?' && !pos)
        {
            *buffer = 0;
            return ch;
        }
        return line_reader::process_key(ch);
    }
};

static bool _is_potentially_boring(stash_search_result res)
{
    return res.match_type == MATCH_ITEM && res.item.defined()
        && !res.in_inventory
        && (res.item.base_type == OBJ_WEAPONS
            || res.item.base_type == OBJ_ARMOUR
            || res.item.base_type == OBJ_MISSILES
            || res.item.base_type == OBJ_TALISMANS) // TODO: also misc?
        && (res.item.is_identified() || !item_is_branded(res.item))
        || res.match_type == MATCH_FEATURE && feat_is_trap(res.feat);
}

static bool _is_duplicate_for_search(stash_search_result l,
                                     stash_search_result r,
                                     bool ignore_missile_stacks=true)
{
    if (l.in_inventory || r.in_inventory)
        return false;
    if (ignore_missile_stacks &&
        l.item.base_type == OBJ_MISSILES
        && r.item.base_type == OBJ_MISSILES
        && l.item.sub_type == r.item.sub_type
        && l.item.brand == r.item.brand
        && is_shop_item(l.item) == is_shop_item(r.item))
    {
        // Special handling for missile deduplication: ignore that stacks
        // of different sizes have different "names".
        return true;
    }
    // Otherwise just use the search result description.
    // TODO: better handling for items in shops (ideally, ignore price)
    return l.match == r.match;
}

// Filter out useless results in search_stashes
static bool _is_useless_result(const stash_search_result res)
{
    return res.item.defined() && is_useless_item(res.item, false)
           || feat_is_altar(res.feat)
              && !player_can_join_god(feat_altar_god(res.feat), false);
}

// helper for search_stashes
static bool _compare_by_distance(const stash_search_result& lhs,
                                 const stash_search_result& rhs)
{
    if (lhs.player_distance != rhs.player_distance)
    {
        // Sort by increasing distance
        return lhs.player_distance < rhs.player_distance;
    }
    else if (lhs.player_distance == 0)
    {
        // If on the same level, sort by distance to player.
        const int lhs_dist = grid_distance(you.pos(), lhs.pos.pos);
        const int rhs_dist = grid_distance(you.pos(), rhs.pos.pos);
        if (lhs_dist != rhs_dist)
            return lhs_dist < rhs_dist;
    }

    if (lhs.match != rhs.match)
    {
        // Then by name.
        return lhs.match < rhs.match;
    }
    else
        return false;
}

// helper for search_stashes
static bool _compare_by_name(const stash_search_result& lhs,
                             const stash_search_result& rhs)
{
    if (lhs.primary_sort != rhs.primary_sort)
    {
        // Sort first by DESC_QUALNAME for items
        return lhs.primary_sort < rhs.primary_sort;
    }
    else if (!_is_duplicate_for_search(lhs, rhs, true))
        // are the matches not equal for deduplication purposes?
    {
        // Then sort by 1. whether the item is in a shop, and 2. the full
        // stash description (which is DESC_A plus other stuff). The shop
        // check is there so that non-shop ammo (which isn't considered a
        // search duplicate for shop ammo) will be adjacent, and thus
        // collapsible, in _stash_filter_duplicates.
        const bool l_shop = is_shop_item(lhs.item);
        const bool r_shop = is_shop_item(rhs.item);

        return !l_shop && r_shop
            || l_shop == r_shop && lhs.match < rhs.match;
    }
    else if (lhs.player_distance != rhs.player_distance)
    {
        // Then sort by increasing distance
        return lhs.player_distance < rhs.player_distance;
    }
    else
    {
        // If on the same level, sort by distance to player.
        const int lhs_dist = grid_distance(you.pos(), lhs.pos.pos);
        const int rhs_dist = grid_distance(you.pos(), rhs.pos.pos);
        return lhs_dist < rhs_dist;
    }
}

// helper for search_stashes
static bool _compare_by_type(const stash_search_result& lhs,
                             const stash_search_result& rhs)
{
    if (lhs.match_type != rhs.match_type)
        return lhs.match_type < rhs.match_type;
    else if (lhs.match_type == MATCH_ITEM && rhs.match_type == MATCH_ITEM
             && lhs.item.base_type != rhs.item.base_type)
    {
        return lhs.item.base_type < rhs.item.base_type;
    }
    else
        return _compare_by_name(lhs, rhs);
}

static vector<stash_search_result> _inventory_search(const base_pattern &search)
{
    vector<stash_search_result> results;
    for (const item_def &item : you.inv)
    {
        if (!item.defined())
            continue;

        const string s   = Stash::stash_item_name(item);
        const string ann = stash_annotate_item(STASH_LUA_SEARCH_ANNOTATE, &item);
        string haystack = ann + " " + s;
        if (is_dumpable_artefact(item))
            haystack += " " + chardump_desc(item);
        if (search.matches(haystack))
        {
            stash_search_result res;
            res.match = s;
            res.primary_sort = s; // don't use DESC_QUALNAME for inventory items
            res.item = item;
            res.in_inventory = true;
            res.pos = level_pos::current();
            results.push_back(res);
        }
    }

    return results;
}

/*
 * Eliminate boring duplicates from stash search results. Uses `match`
 * to determine whether something is a duplicate.
 *
 * Populates the `duplicates` field of the search results as a side effect.
 *
 * @param in  the search result to filter.
 * @return a vector sorted by `match`.
 */
static vector<stash_search_result> _stash_filter_duplicates(vector<stash_search_result> &in)
{
    vector<stash_search_result> out;
    out.clear();
    out.reserve(in.size());
    // TODO: any problems doing this in place?
    // Everything gets resorted before display.
    stable_sort(in.begin(), in.end(), _compare_by_type);

    for (const stash_search_result &res : in)
    {
        if (out.size() && !out.back().in_inventory &&
            _is_potentially_boring(res) && _is_duplicate_for_search(out.back(),
                                                                    res))
        // don't push_back duplicates
        {
            stash_match_type mtype = out.back().match_type;
            switch (mtype)
            {
            case MATCH_ITEM:
                out.back().duplicate_piles++;
                out.back().duplicates += res.item.quantity;
                break;
            case MATCH_FEATURE:
                // number of piles is meaningless for features; just keep track
                // of how many we've found
                out.back().duplicates++;
                break;
                // We shouldn't get here (shops aren't boring enough to
                // deduplicate). But in case it becomes possible we won't
                // collapse entries.
            default:
                out.push_back(res);
                out.back().duplicate_piles = 0;
                out.back().duplicates = 0;
                break;
            }
        }
        else
        {
            out.push_back(res);
            out.back().duplicate_piles = 0;
            out.back().duplicates = 0;
        }
    }
    return out;
}

void StashTracker::search_stashes(string search_term)
{
    char buf[400];

    update_corpses();
    update_identification();

    if (search_term.empty())
    {
        stash_search_reader reader(buf, sizeof buf);

        bool validline = false;
        msgwin_prompt(stash_search_prompt());
        while (true)
        {
            int ret = reader.read_line();
            if (!ret)
            {
                validline = true;
                break;
            }
            else if (ret == '?')
            {
                show_stash_search_help();
                redraw_screen();
                update_screen();
            }
            else
                break;
        }
        msgwin_reply(validline ? buf : "");

        clear_messages();
        if (!validline || (!*buf && lastsearch.empty()))
        {
            canned_msg(MSG_OK);
            return;
        }
    }
    string csearch_literal = search_term.empty() ? (*buf? buf : lastsearch) : search_term;
    string csearch = csearch_literal;

    bool curr_lev = (csearch[0] == '@' || csearch == ".");
    if (curr_lev)
    {
        csearch.erase(0, 1);
        if (csearch.length() == 0)
            csearch = ".";
    }

    base_pattern *search = nullptr;

    lua_text_pattern ltpat(csearch);
    text_pattern tpat(csearch, true);
    plaintext_pattern ptpat(csearch, true);

    if (lua_text_pattern::is_lua_pattern(csearch))
        search = &ltpat;
    else if (csearch[0] != '='
             && (csearch == "." || csearch == ".." || csearch[0] == '/'
                 || Options.regex_search))
    {
        if (csearch[0] == '/')
            csearch.erase(0, 1);
        tpat = csearch;
        search = &tpat;
    }
    else
    {
        if (csearch[0] == '=')
            csearch.erase(0, 1);
        ptpat = csearch;
        search = &ptpat;
    }

    if (!search->valid() && csearch != "*")
    {
        mprf(MSGCH_PLAIN, "Your search expression is invalid.");
        return ;
    }

    lastsearch = csearch_literal;

    vector<stash_search_result> results;
    if (!curr_lev)
        results = _inventory_search(*search);
    // allowing offlevel stash searching is not useful in descent mode
    get_matching_stashes(*search, results, curr_lev
                                           || crawl_state.game_is_descent());

    if (results.empty())
    {
        mprf(MSGCH_PLAIN, "Can't find anything matching that.");
        return;
    }

    // The spam threshold works a lot better if we use the deduplicated size.
    vector<stash_search_result> dedup_results = _stash_filter_duplicates(results);

    if (dedup_results.size() > SEARCH_SPAM_THRESHOLD)
    {
        mprf(MSGCH_PLAIN, "Too many matches; use a more specific search.");
        return;
    }

    dedup_results.erase(remove_if(dedup_results.begin(), dedup_results.end(),
                                  _is_useless_result),
                        dedup_results.end());

    stash_sort_mode sort_mode = STASH_SORT_TYPE;
    bool filter_useless = true;
    bool default_execute = true;
    while (true)
    {
        bool again;
        // Note that sort_mode and filter_useless can be modified by the
        // following call if requested by the user. Also, "results" will be
        // sorted by the call as appropriate:
        if (filter_useless)
        {
            // use the deduplicated results if we are filtering useless items
            again = display_search_results(dedup_results,
                                           sort_mode,
                                           filter_useless,
                                           default_execute,
                                           search,
                                           csearch == "."
                                           || csearch == "..",
                                           results.size());
        }
        else
        {
            again = display_search_results(results,
                                           sort_mode,
                                           filter_useless,
                                           default_execute,
                                           search,
                                           csearch == "."
                                           || csearch == "..",
                                           dedup_results.size());
        }
        if (!again)
            break;
    }
}

void StashTracker::get_matching_stashes(
        const base_pattern &search,
        vector<stash_search_result> &results,
        bool curr_lev)
    const
{
    level_id curr = level_id::current();
    for (const auto &entry : levels)
    {
        if (curr_lev && curr != entry.first)
            continue;
        entry.second.get_matching_stashes(search, results);
    }

    for (stash_search_result &result : results)
    {
        int ldist = level_distance(curr, result.pos.id);
        if (ldist == -1)
            ldist = 1000;

        result.player_distance = ldist;
    }
}

class StashSearchMenu : public Menu
{
public:
    StashSearchMenu(const char* sort_style_,const char* filtered_)
        : Menu(MF_SINGLESELECT | MF_ALLOW_FORMATTING | MF_ARROWS_SELECT
            | MF_INIT_HOVER),
          request_toggle_sort_method(false),
          request_toggle_filter_useless(false),
          sort_style(sort_style_),
          filtered(filtered_),
          search(nullptr)
    { }

public:
    bool request_toggle_sort_method;
    bool request_toggle_filter_useless;
    const char* sort_style;
    const char* filtered;
    base_pattern *search;

protected:
    bool process_key(int key) override;
    virtual formatted_string calc_title() override;
    bool examine_index(int i) override;
};

class StashMenuEntry : public MenuEntry
{
public:
    StashMenuEntry(const string &txt = string(),
               MenuEntryLevel lev = MEL_ITEM,
               colour_t col = MENU_ITEM_STOCK_COLOUR,
               int qty  = 0,
               int hotk = 0,
               bool _here = false)
        : MenuEntry(txt, lev, qty, hotk),
        here(_here), main_colour(col), alt_colour(DARKGREY)
    {
        toggle_colour(true);
    }

    stash_search_result *get_search_result() const
    {
        return static_cast<stash_search_result *>(data);
    }

    void toggle_colour(bool main)
    {
        colour = main ?  main_colour : alt_colour;
    }

    void set_here_enabled(bool e)
    {
        toggle_colour(!no_travel_needed() || e);
    }

    bool no_travel_needed() const { return here; }
protected:
    bool here;
    colour_t main_colour;
    colour_t alt_colour;
};

formatted_string StashSearchMenu::calc_title()
{
    const int num_matches = item_count(false);
    const int num_alt_matches = title->quantity;
    formatted_string fs;
    fs.textcolour(title->colour);
    string prefixes[] = {
        make_stringf("%d match%s",
            num_alt_matches, num_alt_matches == 1 ? "" : "es"),
        make_stringf("%d match%s",
            num_matches, num_matches == 1 ? "" : "es"),
    };
    const bool f = num_matches != num_alt_matches;
    fs.cprintf(prefixes[f]);
    if (num_matches == 0 && filtered)
    {
        // TODO: it might be better to just force filtered=false in the
        // display loop if only useless items are found.
        fs += formatted_string::parse_string(
            "<lightgrey>"
            ": only useless items found; press <w>=</w> to show."
            "                    "
            "</lightgrey>");
    }
    else
    {
        fs += formatted_string::parse_string(make_stringf(
            "<lightgrey>"
            ": <w>%s</w> [toggle: <w>!</w>],"
            " by <w>%s</w> [<w>/</w>],"
            " <w>%s</w> useless & duplicates [<w>=</w>]"
            "</lightgrey>",
            menu_action == ACT_EXECUTE ? "travel" : "view  ",
            sort_style, filtered));
    }
    fs.cprintf(string(max(0, strwidth(prefixes[!f])-strwidth(prefixes[f])),
                      ' '));
    return fs;
}

bool StashSearchMenu::process_key(int key)
{
    if (key == '/')
    {
        request_toggle_sort_method = true;
        return false;
    }
    else if (key == '=')
    {
        request_toggle_filter_useless = true;
        return false;
    }

    auto cur_action = menu_action;
    auto ret = Menu::process_key(key);
    if (cur_action != menu_action)
    {
        // recolor items at the player's position
        for (auto *me : items)
        {
            auto *sme = dynamic_cast<StashMenuEntry *>(me);
            if (me)
                sme->set_here_enabled(menu_action != ACT_EXECUTE);
        }
        update_menu();
#ifdef USE_TILE_WEB
        webtiles_update_items(0, items.size() - 1);
#endif
    }
    return ret;
}

bool StashSearchMenu::examine_index(int i)
{
    ASSERT(i >= 0 && i < static_cast<int>(items.size()));

    const StashMenuEntry *sme = dynamic_cast<const StashMenuEntry *>(items[i]);
    const stash_search_result *res = sme->get_search_result();

    if (res->item.defined())
    {
        item_def it = res->item;
        // pass the level as a prop, not very elegant
        it.props["level_id"].get_string() = res->pos.id.describe();
        if (!describe_item(it,
            [this](string& desc)
            {
                if (search)
                    desc = search->match_location(desc).annotate_string("lightcyan");
            }))
        {
            return false;
        }
    }
    else if (res->shop)
        res->shop->show_menu(res->pos);
    else
    {
        level_excursion le;
        le.go_to(res->pos.id);
        describe_feature_wide(res->pos.pos);
    }
    return true;
}

// Returns true to request redisplay if display method was toggled
bool StashTracker::display_search_results(
    vector<stash_search_result> &results_in,
    stash_sort_mode& sort_mode,
    bool& filter_useless,
    bool& default_execute,
    base_pattern* search,
    bool nohl,
    size_t num_alt_results)
{
    vector<stash_search_result> * results = &results_in;

    if (sort_mode == STASH_SORT_DIST)
        stable_sort(results->begin(), results->end(), _compare_by_distance);
    else if (sort_mode == STASH_SORT_NAME)
        stable_sort(results->begin(), results->end(), _compare_by_name);
    else if (sort_mode == STASH_SORT_TYPE)
        stable_sort(results->begin(), results->end(), _compare_by_type);

    StashSearchMenu stashmenu(sort_mode == STASH_SORT_DIST ? "dist"
                              : sort_mode == STASH_SORT_TYPE ? "type"
                                                             : "name",
                              filter_useless ? "hide" : "show");
    stashmenu.set_tag("stash");
    stashmenu.action_cycle = Menu::CYCLE_TOGGLE;
    stashmenu.menu_action  = default_execute ? Menu::ACT_EXECUTE
                                             : Menu::ACT_EXAMINE;
    string title = "match";
    if (!nohl)
        stashmenu.search = search;

    MenuEntry *mtitle = new MenuEntry(title, MEL_TITLE);
    // Abuse of the quantity field.
    mtitle->quantity = num_alt_results;
    stashmenu.set_title(mtitle);

    bool need_here_subtitle = stashmenu.menu_action == Menu::ACT_EXECUTE
                                                        && sort_mode == STASH_SORT_DIST;
    bool need_there_subtitle = false;
    StashMenuEntry *first_hdr = nullptr;

    menu_letter hotkey;
    int initial_snap = -1;
    for (stash_search_result &res : *results)
    {
        ostringstream matchtitle;
        const bool here = res.pos.id == level_id::current() && res.pos.pos == you.pos();

        // handled on first result, show the `here` subtitle if there is
        // an item of some kind here
        if (need_here_subtitle && (here || res.in_inventory))
        {
            // LIGHTCYAN for better contrast. XX change the default?
            first_hdr = new StashMenuEntry("Results at your position",
                                                    MEL_SUBTITLE, LIGHTCYAN);
            stashmenu.add_entry(first_hdr);
            // only show the `elsewhere` subtitle if there are any `here`
            // results
            need_there_subtitle = true;
        }

        need_here_subtitle = false;

        if (need_there_subtitle && !(here || res.in_inventory))
        {
            const string cycle_keyhelp = " <lightgrey>([<w>,</w>] to cycle)</lightgrey>";
            stashmenu.add_entry(new StashMenuEntry(
                "Results elsewhere" + cycle_keyhelp, MEL_SUBTITLE, LIGHTCYAN));
            ASSERT(first_hdr);
            first_hdr->text += cycle_keyhelp;
            need_there_subtitle = false;
            initial_snap = static_cast<int>(stashmenu.item_count());
        }

        if (!res.in_inventory)
        {
            if (const uint8_t waypoint = travel_cache.is_waypoint(res.pos))
                matchtitle << "(" << waypoint << ") ";
            if (here)
                matchtitle << "[right here] ";
            else
                matchtitle << "[" << res.pos.id.describe() << "] ";
        }

        matchtitle << res.match;
        if (res.duplicates > 0)
        {
            matchtitle << " (" << res.duplicates << " further duplicate" <<
                (res.duplicates == 1 ? "" : "s");
            if (res.duplicates != res.duplicate_piles  // piles are only
                                                       // meaningful for items
                && res.match_type == MATCH_ITEM)
            {
                matchtitle << " in " << res.duplicate_piles
                           << " pile" << (res.duplicate_piles == 1 ? "" : "s");
            }
            matchtitle << ")";
        }

        int colour = MENU_ITEM_STOCK_COLOUR;
        if (res.shop && !res.shop->is_visited()) // ???
            colour = CYAN;
        else if (res.item.defined())
        {
            const int itemcol = menu_colour(res.item.name(DESC_PLAIN).c_str(),
                                        item_prefix(res.item, false), "pickup", false);
            if (itemcol != -1)
                colour = itemcol;
        }

        StashMenuEntry *me = new StashMenuEntry(matchtitle.str(), MEL_ITEM,
                                            colour, 1, (int) hotkey, here);
        me->data = &res;

        // set items on this position to darkgrey if we're in travel mode
        me->set_here_enabled(stashmenu.menu_action != Menu::ACT_EXECUTE);

        if (res.item.defined())
        {
            vector<tile_def> item_tiles;
            get_tiles_for_item(res.item, item_tiles, false);
            for (const auto &tile : item_tiles)
                me->add_tile(tile);
        }
        else if (res.shop)
            me->add_tile(tile_def(tileidx_shop(&res.shop->shop)));
        else if (feat_is_runed(res.feat))
        {
            // Handle large doors and huge gates
            me->add_tile(tile_def(tileidx_feature_base(res.feat)));
        }
        else
            me->add_tile(tile_def(tileidx_feature_base(res.feat)));

        stashmenu.add_entry(me);
        hotkey++;
    }
    if (initial_snap > 0)
        stashmenu.set_hovered(initial_snap);

    stashmenu.on_single_selection = [](const MenuEntry& item)
    {
        const StashMenuEntry *sme = dynamic_cast<const StashMenuEntry *>(&item);
        const stash_search_result *res = sme->get_search_result();
        if (!sme->no_travel_needed())
        {
            // XX if no travel needed, do something else? show description?
            level_pos lp = res->pos;
            if (show_map(lp, true, true))
            {
                start_translevel_travel(lp);
                return false;
            }
        }
        return true;
    };

    // XX it would be possible to start the hover on a travelable item. Would
    // this be too confusing? (This was my initial implementation, actually,
    // and it was a bit confusing. But maybe it's a typical use case. The
    // existence of [,] mitigates the need for this a bit.)

    vector<MenuEntry*> sel = stashmenu.show();
    redraw_screen();
    update_screen();
    default_execute = stashmenu.menu_action == Menu::ACT_EXECUTE;
    if (stashmenu.request_toggle_sort_method)
    {
        if (sort_mode < STASH_SORT_DIST)
            sort_mode = static_cast<stash_sort_mode>(sort_mode + 1);
        else
            sort_mode = STASH_SORT_TYPE;
        return true;
    }
    if (stashmenu.request_toggle_filter_useless)
    {
        filter_useless = !filter_useless;
        return true;
    }
    return false;
}

void StashTracker::update_corpses()
{
    if (you.elapsed_time - last_corpse_update < ROT_TIME_FACTOR)
        return;

    const int rot_time =
        (you.elapsed_time - last_corpse_update) / ROT_TIME_FACTOR;

    last_corpse_update = you.elapsed_time;

    for (auto &entry : levels)
        entry.second._update_corpses(rot_time);
}

void StashTracker::update_identification()
{
    if (!have_passive(passive_t::identify_items))
        return;

    for (auto &entry : levels)
        entry.second._update_identification();
}

//////////////////////////////////////////////

ST_ItemIterator::ST_ItemIterator()
{
    m_stash_level_it = StashTrack.levels.begin();
    new_level();
    //(*this)++;
}

ST_ItemIterator::operator bool() const
{
    return m_item != nullptr;
}

const item_def& ST_ItemIterator::operator *() const
{
    return *m_item;
}

const item_def* ST_ItemIterator::operator->() const
{
    return m_item;
}

const level_id &ST_ItemIterator::place()
{
    return m_place;
}

const ShopInfo* ST_ItemIterator::shop()
{
    return m_shop;
}

unsigned        ST_ItemIterator::price()
{
    return m_price;
}

const ST_ItemIterator& ST_ItemIterator::operator ++ ()
{
    m_item = nullptr;
    m_shop = nullptr;

    const LevelStashes &ls = m_stash_level_it->second;

    if (m_stash_it == ls.m_stashes.end())
    {
        if (m_shop_it == ls.m_shops.end())
        {
            ++m_stash_level_it;
            if (m_stash_level_it == StashTrack.levels.end())
                return *this;

            new_level();
            return *this;
        }
        m_shop = &(*m_shop_it);

        if (m_shop_item_it != m_shop->shop.stock.end())
        {
            const item_def &item = *m_shop_item_it++;
            m_item  = &item;
            ASSERT(m_item->defined());
            m_price = item_price(item, m_shop->shop);
            return *this;
        }

        ++m_shop_it;
        if (m_shop_it != ls.m_shops.end())
            m_shop_item_it = m_shop_it->shop.stock.begin();

        ++(*this);
    }
    else
    {
        if (m_stash_item_it != m_stash_it->second.items.end())
        {
            m_item = &(*m_stash_item_it++);
            ASSERT(m_item->defined());
            return *this;
        }

        ++m_stash_it;
        if (m_stash_it == ls.m_stashes.end())
        {
            ++(*this);
            return *this;
        }

        m_stash_item_it = m_stash_it->second.items.begin();
        ++(*this);
    }

    return *this;
}

void ST_ItemIterator::new_level()
{
    m_item  = nullptr;
    m_shop  = nullptr;
    m_price = 0;

    if (m_stash_level_it == StashTrack.levels.end())
        return;

    const LevelStashes &ls = m_stash_level_it->second;

    m_place = ls.m_place;

    m_stash_it = ls.m_stashes.begin();
    if (m_stash_it != ls.m_stashes.end())
    {
        m_stash_item_it = m_stash_it->second.items.begin();
        if (m_stash_item_it != m_stash_it->second.items.end())
        {
            m_item = &(*m_stash_item_it++);
            ASSERT(m_item->defined());
        }
    }

    m_shop_it = ls.m_shops.begin();
    if (m_shop_it != ls.m_shops.end())
    {
        const ShopInfo &si = *m_shop_it;

        m_shop_item_it = si.shop.stock.begin();

        if (m_item == nullptr && m_shop_item_it != si.shop.stock.end())
        {
            const item_def &item = *m_shop_item_it++;
            m_item  = &item;
            ASSERT(m_item->defined());
            m_price = item_price(item, si.shop);
            m_shop  = &si;
        }
    }
}

ST_ItemIterator ST_ItemIterator::operator ++ (int)
{
    const ST_ItemIterator copy = *this;
    ++(*this);
    return copy;
}
