// Where the functions of sectors and of the path finder sit. The program has the same code, but without the ways into range.
#include "logic/bind.h"
#include "logic/ways.h"
#include "port/compiler.h"
#include <span>
#include <vector>

namespace hgn::logic {
namespace {
using Bindings = std::vector<port::Binding>;
template <auto Fn, port::Convention C = Thiscall> void both(Bindings& v, addr program, addr logic, const char* name) {
    v.push_back(port::bind<Fn, C>("hooligans", program, name));
    v.push_back(port::bind<Fn, C>("logix", logic, name));
}
template <auto Fn> void both_method(Bindings& v, addr program, addr logic, const char* name) { both<&Method<Fn>::call>(v, program, logic, name); }
// For functions that use the tables or variables of their module.
template <auto InProgram, auto InLogic> void each(Bindings& v, addr program, addr logic, const char* name) {
    v.push_back(port::bind<InProgram, Thiscall>("hooligans", program, name));
    v.push_back(port::bind<InLogic, Thiscall>("logix", logic, name));
}

template <uint8_t kWho> bool is_open(const SectorBorder* b) { return b->is_open(kWho); }
template <uint8_t kWho> void set_open(SectorBorder* b, bool on) { b->set_open(kWho, on); }
template <const WayModule& kModule> int32_t index_of_border(SectorBorder* b) {
    if (b->id == -1) b->id = guest::ref<Ptr<Sectors>>(port::place(kModule.name, kModule.sectors))->index_of(b);
    return b->id;
}
int32_t id_of(const Sectors*, const Sector* s) { return s ? s->id : -1; }

template <const WayModule& kModule> WayPoint* new_point(WayPoint* p, int32_t x, int32_t y, SectorBorder* b) { return construct(kModule, p, x, y, b); }
template <const WayModule& kModule> WayPoint* new_border_point(WayPoint* p, SectorBorder* b) { return construct(kModule, p, b); }
WayPoint* copy_point(WayPoint* p, const WayPoint* from) { return copy(p, *from); }
template <const WayModule& kModule, class T> void end(T* object) { destruct(kModule, object); }
template <const WayModule& kModule, class T> T* begin(T* object) { return construct(kModule, object); }
WayPoint* first_point(const Way* w) { return w->start.get(); }
int32_t compare_points(const addr* a, const addr* b) { return int32_t(*a - *b) / int32_t(sizeof(WayPoint)); }
WayPoint* same_border(PathFinder*, const WayPoint* p, const PointList* l) { return l->same_border(p); }
void add_sorted(PathFinder*, WayPoint* p, PointList* l) { l->add_sorted(p); }
void destroy_points(PathFinder*, PointList* l) { l->destroy_points(); }
bool may_pass(const PathFinder* f, WayPoint* p, const WayPoint* before, int32_t range, int32_t x, int32_t y, bool shooting) { return f->may_pass(p, before, range, x, y, shooting); }
template <const WayModule& kModule> WayPoint* delete_waypoint(WayPoint* first, uint32_t flags) {
    const addr start = guest::to_guest(first);
    if (flags & 2) {
        const addr allocation = start - 4;
        port::ArrayDestruction{start, uint32_t(sizeof(WayPoint)), guest::ref<uint32_t>(allocation), [](addr point) {
            destruct(kModule, guest::ptr<WayPoint>(point));
        }}.from_first();
        guest::free(allocation);                  // the array branch always frees the count-prefixed block
    } else {
        destruct(kModule, first);
        if (flags & 1) guest::free(start);
    }
    return first;
}
} // namespace

std::span<const port::Binding> way_bindings() {
    static const Bindings all = [] {
        Bindings v;
        both_method<&Sectors::sector>(v, 0x4784b0, 0x10065bf0, "Sectors::sector");
        both_method<&Sectors::border>(v, 0x478490, 0x10065bd0, "Sectors::border");
        both_method<&Sectors::vertex>(v, 0x478470, 0x10065bb0, "Sectors::vertex");
        both_method<&Sectors::index_of>(v, 0x4784d0, 0x10065c10, "Sectors::index_of");
        both<&id_of>(v, 0x478500, 0x10065c40, "Sectors::id_of");
        both_method<&Sector::border>(v, 0x478170, 0x100658e0, "Sector::border");
        both_method<&Sector::connect>(v, 0x4781f0, 0x10065910, "Sector::connect");
        each<&index_of_border<kProgramWays>, &index_of_border<kLogicWays>>(v, 0x478230, 0x10065950, "SectorBorder::index");
        both_method<&SectorBorder::middle>(v, 0x478250, 0x10065970, "SectorBorder::middle");
        both_method<&SectorBorder::touches>(v, 0x4782d0, 0x100659f0, "SectorBorder::touches");
        both<&is_open<SectorBorder::kWalk>>(v, 0x478310, 0x10065a30, "SectorBorder::is_open(walk)");
        both<&is_open<SectorBorder::kDrive>>(v, 0x478330, 0x10065a50, "SectorBorder::is_open(drive)");
        v.push_back(at<&is_open<SectorBorder::kShoot>>(0x10065a70, "SectorBorder::is_open(shoot)"));
        both<&is_open<SectorBorder::kThrow>>(v, 0x478350, 0x10065a90, "SectorBorder::is_open(throw)");
        both<&set_open<SectorBorder::kWalk>>(v, 0x478370, 0x10065ab0, "SectorBorder::set_open(walk)");
        both<&set_open<SectorBorder::kDrive>>(v, 0x478390, 0x10065ad0, "SectorBorder::set_open(drive)");
        both<&set_open<SectorBorder::kShoot>>(v, 0x4783b0, 0x10065af0, "SectorBorder::set_open(shoot)");
        both<&set_open<SectorBorder::kThrow>>(v, 0x4783d0, 0x10065b10, "SectorBorder::set_open(throw)");

        each<&new_point<kProgramWays>, &new_point<kLogicWays>>(v, 0x4b4580, 0x100666b0, "WayPoint::construct");
        each<&new_border_point<kProgramWays>, &new_border_point<kLogicWays>>(v, 0x4b45c0, 0x100666f0, "WayPoint::construct(border)");
        both<&copy_point>(v, 0x4b4620, 0x10066750, "WayPoint::copy");
        each<&end<kProgramWays, WayPoint>, &end<kLogicWays, WayPoint>>(v, 0x4b4670, 0x100667a0, "WayPoint::destruct");
        each<&delete_waypoint<kProgramWays>, &delete_waypoint<kLogicWays>>(v, 0x4b4320, 0x100687f0, "WayPoint::delete");
        both_method<&WayPoint::connect>(v, 0x4b4690, 0x100667c0, "WayPoint::connect");
        both_method<&WayPoint::begin>(v, 0x4b4710, 0x10066840, "WayPoint::begin");
        both_method<&WayPoint::rate>(v, 0x4b4770, 0x100668a0, "WayPoint::rate");
        both_method<&WayPoint::length_so_far>(v, 0x4b47b0, 0x100668e0, "WayPoint::length_so_far");
        v.push_back(method<&WayPoint::length_left>(0x10066910, "WayPoint::length_left"));
        both_method<&WayPoint::sector_ahead>(v, 0x4b47e0, 0x10066950, "WayPoint::sector_ahead");
        both_method<&WayPoint::sector_behind>(v, 0x4b4800, 0x10066970, "WayPoint::sector_behind");
        both_method<&WayPoint::rate_again>(v, 0x4b4820, 0x10066990, "WayPoint::rate_again");
        v.push_back(method<&WayPoint::straighten>(0x100669c0, "WayPoint::straighten"));
        v.push_back(method<&WayPoint::pull_to_line>(0x10066c40, "WayPoint::pull_to_line"));
        v.push_back(method<&WayPoint::sees>(0x10066ec0, "WayPoint::sees"));

        each<&begin<kProgramWays, Way>, &begin<kLogicWays, Way>>(v, 0x4b43a0, 0x10069120, "Way::construct");
        each<&end<kProgramWays, Way>, &end<kLogicWays, Way>>(v, 0x4b43e0, 0x10069160, "Way::destruct");
        both_method<&Way::start_sector>(v, 0x4b4400, 0x10069180, "Way::start_sector");
        both_method<&Way::goal_sector>(v, 0x4b4430, 0x100691b0, "Way::goal_sector");
        both_method<&Way::set>(v, 0x4b4460, 0x100691e0, "Way::set");
        v.push_back(port::bind<&first_point, Thiscall>("hooligans", 0x4b4540, "Way::start"));
        v.push_back(method<&Way::reverse>(0x100692c0, "Way::reverse"));

        each<&begin<kProgramWays, PathFinder>, &begin<kLogicWays, PathFinder>>(v, 0x4b2f10, 0x100671f0, "PathFinder::construct");
        each<&end<kProgramWays, PathFinder>, &end<kLogicWays, PathFinder>>(v, 0x4b2f60, 0x10067240, "PathFinder::destruct");
        both_method<&PathFinder::use>(v, 0x4b2fb0, 0x10067290, "PathFinder::use");
        both_method<&PathFinder::forget>(v, 0x4b3250, 0x100676e0, "PathFinder::forget");
        both_method<&PathFinder::find>(v, 0x4b2fd0, 0x100672b0, "PathFinder::find");
        v.push_back(method<&PathFinder::find_into_range>(0x10067390, "PathFinder::find_into_range"));
        both_method<&PathFinder::find_road>(v, 0x4b30b0, 0x10067480, "PathFinder::find_road");
        both_method<&PathFinder::known>(v, 0x4b3170, 0x10067540, "PathFinder::known");
        v.push_back(method<&PathFinder::known_into_range>(0x10067620, "PathFinder::known_into_range"));
        both_method<&PathFinder::keep>(v, 0x4b32a0, 0x10067730, "PathFinder::keep");
        v.push_back(method<&PathFinder::keep_into_range>(0x10067770, "PathFinder::keep_into_range"));
        both_method<&PathFinder::search>(v, 0x4b32e0, 0x100677b0, "PathFinder::search");
        both_method<&PathFinder::search_road>(v, 0x4b3b00, 0x10067fd0, "PathFinder::search_road");
        v.push_back(method<&PathFinder::search_into_range>(0x100688f0, "PathFinder::search_into_range"));
        v.push_back(at<&may_pass>(0x10068840, "PathFinder::may_pass"));
        both<&compare_points, Cdecl>(v, 0x4b3a80, 0x10067f50, "compare_points");
        both<&add_sorted>(v, 0x4b41e0, 0x100686b0, "PointList::add_sorted");
        both<&same_border>(v, 0x4b4290, 0x10068760, "PointList::same_border");
        both<&destroy_points>(v, 0x4b42c0, 0x10068790, "PointList::destroy_points");
        return v;
    }();
    return all;
}
} // namespace hgn::logic
