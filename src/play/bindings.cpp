// What the player sees of a mission: where the rewritten functions sit in the original program.
#include "play/bindings.h"
#include "play/arrays.h"
#include "play/effects.h"
#include "play/loading.h"
#include "play/resources.h"
#include "play/sounds.h"
#include "play/tiles.h"
#include "play/world.h"

namespace hgn::play {
namespace {
using enum port::Convention;
template <auto Function, port::Convention C = Thiscall> constexpr port::Binding at(addr place, const char* name) { return port::bind<Function, C>("hooligans", place, name); }

// Functions of the original with other parameters than ours.
SpaceNode* low_half(SpaceNode* n) { return n->create_half(SpaceNode::kLow); }
SpaceNode* high_half(SpaceNode* n) { return n->create_half(SpaceNode::kHigh); }
bool lies_in(SpaceBounds* o, SpaceBounds* n) { return n->contains(*o); }
template <SpaceNode::Half Half> bool load_half(SpaceNode* n, XIIIStream* s) { return space::load_half(n, s, Half); }
template <SpaceNode::Half Half> bool save_half(SpaceNode* n, XIIIStream* s) { return space::save_half(n, s, Half); }
bool touches(SpaceBounds* a, SpaceBounds* b) { return a->touches(*b); }
Point* clear_point(Point* p) {
    *p = {};
    return p;
}
Point* copy_point(Point* p, const Point* from) {
    *p = *from;
    return p;
}
Point* set_point(Point* p, int32_t x, int32_t y) {
    *p = {x, y};
    return p;
}
void link_object(SpaceObject* o, SpaceNode* n) { n->link(o); }
void insert_object(View* v, SpaceObject* o) { o->insert_below(v); }
SpaceBounds* construct_bounds(SpaceBounds* b) { return space::construct_bounds(b, {}, {}, tables::kSpaceBounds); }
SpaceObject* construct_object(SpaceObject* o) { return space::construct_object(o, tables::kSpaceObject); }
void run_opponents(MissionLevel*) { mission::run_opponents(); }
void effect_ends(base::List*, base::List* effect) { layers::remove_effect(thing_layer().get(), effect); }
void insert_elements(base::Array* a, int32_t place, int32_t n) { a->insert(place, n, arrays::kSize); }
bool find_sorted_place(base::Array* a, const addr* wanted, int32_t* place) { return a->find_sorted(&base::Array::compare, wanted, a->data.get(), a->count, arrays::kSize, place); }
base::Array* insert_sorted(base::Array* a, const addr* element) {
    arrays::insert_sorted(*a, guest::ptr<void>(*element));
    return a;
}
template <auto> struct member;
template <class T, class R, class... A, R (T::*F)(A...)> struct member<F> { static R run(T* self, A... a) { return (self->*F)(a...); } };
template <class T, class R, class... A, R (T::*F)(A...) const> struct member<F> { static R run(T* self, A... a) { return (self->*F)(a...); } };
float set_part(Gore* g, float part) { return g->part = part; }
template <class> struct MemberOf;
template <class Class, class Value> struct MemberOf<Value Class::*> { using Owner = Class; using Type = Value; };
template <auto Member> void set_member(typename MemberOf<decltype(Member)>::Owner* o, typename MemberOf<decltype(Member)>::Type value) { o->*Member = value; }

constexpr port::Binding kTable[] = {
    // space
    at<&space::smallest_node>(0x401020, "XIIIBSPNode::get_smallest"),
    at<&space::create_node>(0x401030, "XIIIBSPNode::create_node"),
    at<&space::color<255,255,255>>(0x4010e0, "XIIIBSPBounds::get_color"),
    at<&low_half>(0x401100, "XIIIBSPNode::create_low"),
    at<&high_half>(0x4011a0, "XIIIBSPNode::create_high"),
    at<&space::do_clear>(0x401260, "XIIIBSPNode::on_free"),
    at<&lies_in>(0x4012b0, "XIIIBSPBounds::lies_in"),
    at<&space::color<64, 64, 64>>(0x401300, "XIIIBSPNode::get_color"),
    at<&member<&SpaceNode::announce>::run>(0x401320, "XIIIBSPNode::announce"),
    at<&member<&SpaceNode::show_to>::run>(0x401470, "XIIIBSPNode::show_to"),
    at<&member<&SpaceNode::copy_to>::run>(0x4015a0, "XIIIBSPNode::copy_to"),
    at<&member<&SpaceObject::insert_below>::run>(0x4016d0, "XIIIBSPObject::insert_below"),
    at<&space::load_place>(0x433eb0, "XIIIBSPBounds::load_place"),
    at<&space::save_place>(0x433ef0, "XIIIBSPBounds::save_place"),
    at<&space::load_size>(0x433f30, "XIIIBSPBounds::load_size"),
    at<&space::save_size>(0x433f70, "XIIIBSPBounds::save_size"),
    at<&space::draw>(0x433fb0, "XIIIBSPBounds::draw"),
    at<&space::draw_part>(0x434160, "XIIIBSPBounds::draw_part"),
    at<&space::load_objects>(0x434410, "XIIIBSPNode::load_objects"),
    at<&space::save_objects>(0x4344c0, "XIIIBSPNode::save_objects"),
    at<&load_half<SpaceNode::kLow>>(0x434520, "XIIIBSPNode::load_low"),
    at<&save_half<SpaceNode::kLow>>(0x434590, "XIIIBSPNode::save_low"),
    at<&load_half<SpaceNode::kHigh>>(0x4345e0, "XIIIBSPNode::load_high"),
    at<&save_half<SpaceNode::kHigh>>(0x434650, "XIIIBSPNode::save_high"),
    at<&space::draw_node>(0x4346a0, "XIIIBSPNode::draw"),
    at<&space::draw_node_part>(0x434910, "XIIIBSPNode::draw_part"),
    at<&space::next_line>(0x434ca0, "next_line"),
    at<&touches>(0x434cc0, "XIIIBSPBounds::touches"),
    at<&clear_point>(0x434d10, "tPoint::tPoint"),
    at<&copy_point>(0x434d20, "tPoint::operator="),
    at<&set_point>(0x434d40, "tPoint::set"),

    // files of a mission
    at<&loading::on_populate>(0x437d10, "HGLevel::on_populate"),
    at<&loading::create_sound_source>(0x437de0, "HGLevel::create_sound_source"),
    at<&loading::on_populate_loader>(0x437e80, "HGLevel::on_populate_loader"),
    at<&loading::on_pre_load_source>(0x437ed0, "HGLevel::on_pre_load_source"),
    at<&loading::on_post_populate>(0x437ee0, "HGLevel::on_post_populate"),
    at<&loading::load>(0x438080, "HGLevel::load"),
    at<&loading::load_opponents>(0x438d90, "HGLevel::load_opponents"),
    at<&loading::do_deactivate>(0x439020, "HGLevel::do_deactivate"),
    at<&loading::on_free>(0x439040, "HGLevel::on_free"),
    at<&loading::set_cells>(0x439190, "HGLevel::set_cells"),
    at<&loading::width>(0x4391a0, "HGLevel::width"),
    at<&loading::height>(0x4391b0, "HGLevel::height"),
    at<&loading::is_free>(0x4391c0, "HGLevel::is_free"),
    at<&loading::start_place>(0x4392a0, "HGLevel::start_place"),

    // tiles
    at<&tiles::create_tile, Cdecl>(0x437b30, "HGTile::create"),
    at<&tiles::create_set, Cdecl>(0x4415a0, "HGTileSet::create"),
    at<&tiles::load>(0x441640, "HGTileSet::load"),
    at<&member<&TileSet::graphic>::run>(0x441800, "HGTileSet::graphic"),
    at<&tiles::is_water>(0x439200, "HGLevel::is_water"),
    at<&tiles::draw>(0x434d80, "HGTileGraphic::draw"),
    at<&tiles::draw_water>(0x434f30, "HGTileGraphic::draw_water"),
    at<&tiles::on_populate>(0x4350e0, "HGTileGraphic::on_populate"),
    at<&tiles::on_free>(0x4352f0, "HGTileGraphic::on_free"),
    at<&tiles::do_select_frame>(0x435330, "HGTileGraphic::on_select_frame"),
    at<&tiles::scroll>(0x435380, "HGTileGraphic::scroll"),
    at<&tiles::follow>(0x435830, "HGTileGraphic::follow"),
    at<&tiles::show>(0x435970, "HGTileGraphic::show"),
    at<&tiles::on_mouse_down>(0x435c00, "HGTileGraphic::on_mouse_down"),
    at<&tiles::on_click>(0x435ca0, "HGTileGraphic::on_mouse_click"),
    at<&tiles::on_double_click>(0x435d40, "HGTileGraphic::on_mouse_double_click"),
    at<&tiles::on_key<true>>(0x435de0, "HGTileGraphic::on_key_down"),
    at<&tiles::on_key<false>>(0x435e10, "HGTileGraphic::on_key_up"),
    at<&tiles::create_patch>(0x435e40, "HGTileGraphic::create_patch"),
    at<&tiles::paste>(0x4360e0, "HGTileGraphic::paste"),
    at<&patch::construct>(0x441840, "HGCleanPatch::HGCleanPatch"),
    at<&space::destruct_object>(0x441960, "XIIIBSPObject::~XIIIBSPObject"),
    at<&patch::on_free>(0x4419c0, "HGCleanPatch::on_free"),
    at<&patch::draw_stain>(0x441a40, "HGCleanPatch::draw_stain"),
    at<&patch::take>(0x441b70, "HGCleanPatch::take"),

    // gore
    at<&gore::create, Cdecl>(0x4445f0, "HGGore::create"),
    at<&gore::construct>(0x444d00, "HGGore::HGGore"),
    at<&gore::on_load_from>(0x444cd0, "HGGore::on_load_from"),
    at<&gore::added>(0x444e10, "HGGore::added"),
    at<&gore::grow>(0x444ed0, "HGGore::grow"),
    at<&set_part>(0x444af0, "HGGore::set_part"),
    at<&set_member<&Gore::sort>>(0x444be0, "HGGore::set_sort"),
    at<&gore::create_node_class, Cdecl>(0x443e10, "HGGoreMapNode::create"),
    at<&gore::create_node>(0x436b60, "HGGoreMapNode::create_node"),
    at<&gore::create_map, Cdecl>(0x444020, "HGGoreMap::create"),
    at<&gore::set_size>(0x4440f0, "HGGoreMap::set_size"),
    at<&gore::add>(0x4375f0, "HGHooliganzLevel::add_gore"),
    at<&gore::load_picture>(0x437c60, "HGGoreResource::load_picture"),
    at<&gore::save_picture>(0x437cc0, "HGGoreResource::save_picture"),

    // mission
    at<&mission::construct>(0x4362b0, "HGHooliganzLevel::HGHooliganzLevel"),
    at<&mission::set_money>(0x4363c0, "HGHooliganzLevel::set_money"),
    at<&mission::compare_things, Cdecl>(0x4363d0, "compare_things"),
    at<&mission::sound_source>(0x436420, "HGHooliganzLevel::create_sound_source"),
    at<&mission::graphic_source>(0x436430, "HGHooliganzLevel::create_graphic_source"),
    at<&mission::on_populate>(0x436440, "HGHooliganzLevel::on_populate"),
    at<&mission::on_free>(0x436c50, "HGHooliganzLevel::on_free"),
    at<&mission::do_clear>(0x436d50, "HGHooliganzLevel::do_clear"),
    at<&run_opponents>(0x436d70, "HGHooliganzLevel::run_opponents"),
    at<&mission::do_select_frame>(0x436e20, "HGHooliganzLevel::on_select_frame"),
    at<&mission::on_pause>(0x437070, "HGHooliganzLevel::on_pause"),
    at<&mission::on_resume>(0x437090, "HGHooliganzLevel::on_resume"),
    at<&mission::draw_screen>(0x437200, "HGHooliganzLevel::draw_screen"),
    at<&mission::look_at>(0x437260, "HGHooliganzLevel::look_at"),
    at<&mission::look_at_thing>(0x437320, "HGHooliganzLevel::look_at_thing"),
    at<&mission::create_selector>(0x437360, "HGHooliganzLevel::create_selector"),
    at<&mission::add_thing>(0x437470, "HGHooliganzLevel::add_thing"),
    at<&mission::find_thing>(0x4375d0, "HGHooliganzLevel::find_thing"),
    at<&mission::add_projectile>(0x437970, "HGHooliganzLevel::add_projectile"),
    at<&mission::add_effect>(0x437ad0, "HGHooliganzLevel::add_effect"),
    at<&mission::start_scroll>(0x407010, "HGHooliganzLevel::start_scroll"),
    at<&mission::stop_scroll>(0x407030, "HGHooliganzLevel::stop_scroll"),
    at<&mission::construct_building>(0x4443e0, "HGBuilding::HGBuilding"),
    at<&construct_bounds>(0x444440, "XIIIBSPBounds::XIIIBSPBounds"),
    at<&mission::see>(0x4444a0, "HGBuilding::see"),
    at<&mission::draw>(0x444590, "HGBuilding::draw"),
    at<&mission::on_populate_selector>(0x444310, "HGSelector::on_populate"),
    at<&mission::on_select>(0x444320, "HGSelector::on_select"),
    at<&mission::on_selector_key_down>(0x444360, "HGSelector::on_key_down"),
    at<&mission::on_selector_key_up>(0x444390, "HGSelector::on_key_up"),

    // things
    at<&thing::construct>(0x439310, "HGThing::HGThing"),
    at<&construct_object>(0x4394c0, "XIIIBSPObject::XIIIBSPObject"),
    at<&thing::destruct>(0x4395e0, "HGThing::~HGThing"),
    at<&thing::on_free>(0x439680, "HGThing::on_free"),
    at<&thing::group_of>(0x4396a0, "HGThing::group_of"),
    at<&thing::add_content>(0x439700, "HGThing::add_content"),
    at<&thing::remove_content>(0x439770, "HGThing::remove_content"),
    at<&thing::act>(0x4397a0, "HGThing::act"),
    at<&thing::show>(0x439950, "HGThing::show"),
    at<&thing::set_covered>(0x439a40, "HGThing::set_covered"),
    at<&thing::set_container>(0x439a80, "HGThing::set_container"),
    at<&thing::create_sprite>(0x439b30, "HGThing::create_sprite"),
    at<&thing::set_selected>(0x439ca0, "HGThing::set_selected"),
    at<&thing::resource_name>(0x439dc0, "HGThing::resource_name"),
    at<&thing::name>(0x439de0, "HGThing::name"),
    at<&thing::color>(0x439e50, "HGThing::color"),
    at<&thing::draw>(0x439ea0, "HGThing::draw"),
    at<&thing::usual_command>(0x439f10, "HGThing::usual_command"),
    at<&thing::can_do>(0x43a070, "HGThing::can_do"),
    at<&thing::can_be_target>(0x43a490, "HGThing::can_be_target"),
    at<&thing::is_hard_core>(0x43aba0, "HGThing::is_hard_core"),
    at<&thing::building_kind>(0x43abe0, "HGThing::building_kind"),
    at<&thing::has_guests>(0x43ac20, "HGThing::has_guests"),
    at<&thing::driver>(0x43ac70, "HGThing::driver"),
    at<&thing::move_to>(0x43c2c0, "HGThing::move_to"),
    at<&member<&SpaceObject::insert_from>::run>(0x43c3f0, "XIIIBSPObject::insert_from"),
    at<&link_object>(0x43c660, "XIIIBSPObject::link"),
    at<&thing::set_shown>(0x43c690, "HGViewThing::set_shown"),
    at<&view_port::see>(0x43c700, "HGViewPort::see"),
    at<&view_port::insert>(0x43c770, "HGView::insert"),
    at<&insert_object>(0x43c8d0, "HGView::insert_object"),
    at<&view_port::show_window>(0x43cb20, "HGView::show_window"),
    at<&view_port::middle>(0x43cd30, "HGView::middle"),
    at<&view_port::scroll_by>(0x43cd70, "HGView::scroll_by"),
    at<&view_port::scroll_to>(0x43cf80, "HGView::scroll_to"),

    // appearance
    at<&appearance::on_populate>(0x43ee60, "HGAppearance::on_populate"),
    at<&appearance::on_free>(0x43f040, "HGAppearance::on_free"),
    at<&appearance::on_mouse_down>(0x43f0c0, "HGAppearance::on_mouse_down"),
    at<&appearance::on_click>(0x43f120, "HGAppearance::on_mouse_click"),
    at<&appearance::on_double_click>(0x43f180, "HGAppearance::on_mouse_double_click"),
    at<&appearance::on_mouse_enter>(0x43f1e0, "HGAppearance::on_mouse_enter"),
    at<&appearance::on_mouse_leave>(0x43f230, "HGAppearance::on_mouse_leave"),
    at<&appearance::on_mouse_move>(0x43f2a0, "HGAppearance::on_mouse_move"),
    at<&appearance::begin_motion>(0x43f340, "HGAppearance::begin_motion"),
    at<&appearance::on_stop_motion>(0x43f420, "HGAppearance::on_stop_motion"),
    at<&appearance::on_move>(0x43f430, "HGAppearance::on_move"),
    at<&appearance::set_mark>(0x43f510, "HGAppearance::set_mark"),
    at<&appearance::show>(0x43f5c0, "HGAppearance::show"),
    at<&appearance::place>(0x43f810, "HGAppearance::place"),
    at<&appearance::show_action>(0x43f8d0, "HGAppearance::show_action"),
    at<&appearance::select_picture>(0x43fcb0, "HGAppearance::select_picture"),
    at<&appearance::play_action_sound>(0x43fdc0, "HGAppearance::play_action_sound"),
    at<&appearance::move_sound>(0x43ff90, "HGAppearance::move_sound"),
    at<&appearance::stop_sound>(0x43ffd0, "HGAppearance::stop_sound"),
    at<&appearance::on_stop_sound>(0x43ffe0, "HGAppearance::on_stop_sound"),
    at<&appearance::order_parts>(0x440000, "HGAppearance::order_parts"),
    at<&appearance::is_transparent>(0x440090, "HGAppearance::is_transparent"),
    at<&appearance::show_shadow>(0x440140, "HGAppearance::show_shadow"),

    // layers
    at<&layers::construct_sprites>(0x436900, "tCollection::tCollection"),
    at<&layers::compare_addresses, Cdecl>(0x4369a0, "compare_addresses"),
    at<&layers::construct_composites>(0x4369c0, "HGSortComposites::HGSortComposites"),
    at<&layers::on_free_things>(0x436a50, "HGThingLayer::on_free"),
    at<&layers::clear_array>(0x436a90, "HGSortComposites::~HGSortComposites"),
    at<&layers::clear_array>(0x436ae0, "HGSortSprites::~HGSortSprites"),
    at<&layers::clear_array>(0x436cf0, "HGThings::~HGThings"),
    at<&layers::clear_array>(0x43e0f0, "tCollection::~tCollection"),
    at<&layers::cells_in_front, Cdecl>(0x43d1b0, "cells_in_front"),
    at<&layers::cells_inside, Cdecl>(0x43d300, "cells_inside"),
    at<&layers::compare_in_composite, Cdecl>(0x43d420, "compare_in_composite"),
    at<&layers::measure>(0x43d520, "HGSortComposite::measure"),
    at<&layers::compare_composites, Cdecl>(0x43d6d0, "compare_composites"),
    at<&layers::compare_sprites, Cdecl>(0x43d980, "compare_sprites"),
    at<&layers::add_thing>(0x43db60, "HGThingLayer::insert_thing"),
    at<&layers::add_effect>(0x43db70, "HGThingLayer::add_effect"),
    at<&layers::add_sprite>(0x43dbf0, "HGThingLayer::add_sprite"),
    at<&layers::remove_effect>(0x43dc70, "HGThingLayer::remove_effect"),
    at<&layers::remove_sprite>(0x43dd90, "HGThingLayer::remove_sprite"),
    at<&layers::add_thing>(0x43de90, "HGThingLayer::add_thing"),
    at<&member<&SpaceObject::unlink>::run>(0x437930, "XIIIBSPObject::unlink"),
    at<&layers::destruct_composite>(0x43e170, "HGSortComposite::~HGSortComposite"),
    at<&layers::remove_thing>(0x43e1e0, "HGThingLayer::remove_thing"),
    at<&insert_elements>(0x43e420, "tCollection::insert"),
    at<&find_sorted_place>(0x43e610, "tCollection::find_place"),
    at<&insert_sorted>(0x43e630, "tCollection::insert_sorted"),
    at<&layers::order_composites>(0x43e450, "HGThingLayer::order_composites"),
    at<&layers::do_select_frame_things>(0x43e690, "HGThingLayer::on_select_frame"),
    at<&layers::switch_frames>(0x43e850, "HGThingLayer::switch_frames"),
    at<&layers::construct_frames>(0x43e9e0, "tCollection::tCollection_sized"),
    at<&layers::show_frames>(0x43ea60, "HGThingLayer::show_frames"),
    at<&layers::add_border>(0x442850, "HGDesktop::add_border"),
    at<&layers::on_populate_desktop>(0x4428f0, "HGDesktop::on_populate"),
    at<&effect_ends>(0x442970, "HGEffects::on_finished"),
    at<&layers::on_populate_tiles>(0x4429b0, "HGTileLayer::on_populate"),
    at<&layers::scroll_tiles_by>(0x442a70, "HGTileLayer::scroll_by"),
    at<&layers::scroll_tiles_to>(0x442aa0, "HGTileLayer::scroll_to"),
    at<&layers::set_map>(0x442ad0, "HGTileLayer::set_map"),
    at<&layers::construct>(0x442b10, "HGLayer::HGLayer"),
    at<&layers::on_populate>(0x442b40, "HGLayer::on_populate"),
    at<&layers::set_size_in_tiles>(0x442b60, "HGLayer::set_size_in_tiles"),
    at<&layers::scroll_by>(0x442b90, "HGLayer::scroll_by"),
    at<&layers::scroll_to>(0x442c00, "HGLayer::scroll_to"),
    at<&layers::copy_to>(0x442c20, "HGLayer::copy_to"),
    at<&layers::is_animating>(0x442c90, "XIIIAnimator::is_animating"),
    at<&layers::do_select_frame>(0x442cc0, "HGProjectileLayer::on_select_frame"),

    // sounds
    at<&sounds::speak>(0x43bc10, "HGSpeechNode::speak"),
    at<&sounds::on_populate_speech>(0x43bd70, "HGSpeechController::on_populate"),
    at<&sounds::say>(0x43be10, "HGSpeechController::say"),
    at<&sounds::on_speech_ends>(0x43bf20, "HGSpeechController::on_stop_sound"),
    at<&sounds::do_play>(0x43bfc0, "HG2DSoundNode::do_play"),
    at<&sounds::do_check>(0x43c020, "HG2DSoundNode::do_check"),
    at<&member<&Sound2D::play_at>::run>(0x43c090, "HG2DSoundNode::play_at"),
    at<&sounds::on_stop>(0x43c0d0, "HG2DSoundNode::on_stop"),
    at<&member<&Sound2D::update>::run>(0x43c140, "HG2DSoundNode::update"),
    at<&sounds::update_volume>(0x43c240, "HG2DSoundNode::update_volume"),
    at<&member<&Sound2D::move>::run>(0x43c250, "HG2DSoundNode::move"),
    at<&member<&Sound2D::change_volume>::run>(0x43c280, "HG2DSoundNode::change_volume"),
    at<&sounds::create>(0x444130, "HG2DSoundController::create_node"),
    at<&sounds::set_ear>(0x4441e0, "HG2DSoundController::set_ear"),
    at<&sounds::add_copy>(0x444240, "HG2DSoundController::add_copy"),
    at<&sounds::check>(0x4442a0, "HG2DSoundController::check"),
    at<&sounds::on_free_chant>(0x442220, "HGChantNode::on_free"),
    at<&sounds::on_populate_chants>(0x442230, "HGChantController::on_populate"),
    at<&sounds::begin_chant>(0x442250, "HGChantController::begin"),
    at<&sounds::end_chant>(0x4425b0, "HGChantController::end"),
    at<&sounds::on_chant_ends>(0x4426a0, "HGChantController::on_stop_sound"),
    at<&sounds::on_select_frame_chants>(0x4426f0, "HGChantController::on_select_frame"),
    at<&sounds::construct_crowd>(0x441c30, "HGFightCrowd::HGFightCrowd"),
    at<&sounds::on_free_crowd>(0x441d00, "HGFightCrowd::on_free"),
    at<&sounds::join>(0x441d10, "HGFightCrowd::join"),
    at<&sounds::step_crowd>(0x441dd0, "HGFightCrowd::step"),
    at<&sounds::move_crowd_sound>(0x441f20, "HGFightCrowd::move_sound"),
    at<&sounds::on_populate_crowds>(0x441fb0, "HGSoundCrowdControl::on_populate"),
    at<&sounds::add_fight>(0x441fd0, "HGSoundCrowdControl::add_fight"),
    at<&sounds::on_select_frame_crowds>(0x442180, "HGSoundCrowdControl::on_select_frame"),

    // effects
    at<&projectiles::load_pictures, Cdecl>(0x442d30, "load_projectiles"),
    at<&projectiles::destroy_pictures, Cdecl>(0x443200, "destroy_projectiles"),
    at<&projectiles::on_populate>(0x443260, "HGProjectile::on_populate"),
    at<&projectiles::begin>(0x443300, "HGProjectile::begin"),
    at<&projectiles::on_stop_motion>(0x443500, "HGProjectile::on_stop_motion"),
    at<&projectiles::on_move>(0x4435e0, "HGProjectile::on_move"),
    at<&emoticon::load_pictures, Cdecl>(0x443730, "load_emoticons"),
    at<&emoticon::destroy_pictures, Cdecl>(0x4439d0, "destroy_emoticons"),
    at<&emoticon::on_populate>(0x443a20, "HGEmoticon::on_populate"),
    at<&emoticon::do_select_frame>(0x443a30, "HGEmoticon::on_select_frame"),

    // resources
    at<&resources::create_node_class, Cdecl>(0x43acc0, "HGResourceNode::create"),
    at<&resources::on_free_node>(0x43af00, "HGResourceNode::on_free"),
    at<&resources::load_data>(0x43af10, "HGResourceNode::load_data"),
    at<&resources::save_data>(0x43b000, "HGResourceNode::save_data"),
    at<&resources::set_own>(0x444a00, "HGResourceNode::set_own"),
    at<&resources::add_user>(0x43b030, "HGResourceNode::add_user"),
    at<&resources::remove_user>(0x43b130, "HGResourceNode::remove_user"),
    at<&resources::create_list, Cdecl>(0x43b230, "HGResourceList::create"),
    at<&resources::create_set, Cdecl>(0x43b2e0, "HGResourceSet::create"),
    at<&resources::load_bytes>(0x43b5b0, "HGResourceSet::load_bytes"),
    at<&resources::save_bytes>(0x43b610, "HGResourceSet::save_bytes"),
    at<&resources::load_things>(0x43b670, "HGResourceSet::load_things"),
    at<&resources::save_things>(0x43b6a0, "HGResourceSet::save_things"),
    at<&resources::on_register_object>(0x43b6c0, "HGResourceSet::on_register_object"),
    at<&resources::on_free>(0x43b700, "HGResourceSet::on_free"),
    at<&resources::use>(0x43b730, "HGResourceSet::use"),
    at<&resources::stop_using>(0x43b7d0, "HGResourceSet::stop_using"),
    at<&resources::stop_using_node>(0x43b870, "HGResourceSet::stop_using_node"),
    at<&resources::load_file>(0x43b8f0, "HGResourceSet::load_file"),
    at<&resources::create_node>(0x43bab0, "HGResourceList::create_node"),
    at<&resources::create_graphic_node>(0x43bb30, "HGGraphicResource::create_node"),
    at<&resources::create_sound_node>(0x43bb80, "HGSoundResource::create_node"),
    at<&resources::create_move, Cdecl>(0x4402a0, "HGResourceMove::create"),
    at<&set_member<&ResourceMove::number>>(0x440420, "HGResourceMove::set_number"),
    at<&set_member<&ResourceMove::sequences>>(0x4404e0, "HGResourceMove::set_sequences"),
    at<&set_member<&ResourceMove::colors>>(0x4405c0, "HGResourceMove::set_colors"),
    at<&set_member<&ResourceMove::repeats>>(0x440680, "HGResourceMove::set_repeats"),
    at<&set_member<&ResourceMove::moves>>(0x440740, "HGResourceMove::set_moves"),
    at<&set_member<&ResourceMove::bytes>>(0x440800, "HGResourceMove::set_bytes"),
    at<&resources::load_sound>(0x4408c0, "HGResourceMove::load_sound"),
    at<&resources::save_sound>(0x440950, "HGResourceMove::save_sound"),
    at<&resources::load_masks>(0x440980, "HGResourceMove::load_masks"),
    at<&resources::save_masks>(0x440a10, "HGResourceMove::save_masks"),
    at<&resources::on_load_from>(0x440a90, "HGResourceMove::on_load_from"),
    at<&resources::do_deactivate_move>(0x440c10, "HGResourceMove::do_deactivate"),
    at<&resources::sequence>(0x440d50, "HGResourceMove::sequence"),
    at<&resources::find>(0x440d90, "HGResourceMove::find"),
    at<&resources::store>(0x440ed0, "HGResourceMove::store"),
    at<&resources::drop>(0x4410a0, "HGResourceMove::drop"),
    at<&resources::animation>(0x441160, "HGResourceMove::animation"),
    at<&resources::part>(0x4411b0, "HGResourceMove::part"),
    at<&resources::copy_colored>(0x4411d0, "HGResourceMove::copy_colored"),
    at<&resources::copy_transparent>(0x441360, "HGResourceMove::copy_transparent"),
};
} // namespace
std::span<const port::Binding> bindings() { return kTable; }
} // namespace hgn::play
