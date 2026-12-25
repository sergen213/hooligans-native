#include "opponents/tasks.h"
#include <limits>

namespace hgn::opponents {
namespace {
int32_t seats_of(const KnownVehicle* v) { return static_cast<const logic::ContainerInfo&>(*v->info).most; }
void append_to(Ptr<Numbers>& list, int32_t v) {
    if (!list) set(list, create_numbers());
    list->append(v);
}
void delete_numbers(Ptr<Numbers>& list) {
    delete_array(list.get());
    list = {};
}
} // namespace

// ---- one vehicle -----------------------------------------------------------------------------------------
void DriveVehicle::construct(KnownVehicle* v, int32_t driver_number, int32_t sector) {
    const int32_t number = v->number(), here = v->sector_number();
    base::construct_xiii_node(base::kProgram, this);
    begin(this, kTable);
    Own::set_id(this, number);
    set(driver, master_mind()->unit(driver_number));
    from = here;
    passengers = waiting = {};
    state = State::New;
    reserved_38 = 0;
    to = sector;
    const int32_t near = nearest_by_road();
    parking = near < 0 ? sector : near;
    patience = 0;
}
int32_t DriveVehicle::nearest_by_road() const {
    const Sectors* const all = sectors_of(master_mind()->map.get());
    const KnownSector* const goal = master_mind()->sector(to);
    if (!goal) return -1;                         // the original crashes
    Sector* const there = goal->sector.get();
    const port::Temporary<int32_t> x, y, goal_x, goal_y;
    middle_of(there, &*goal_x, &*goal_y, all);
    const Sector* nearest = nullptr;
    int32_t least = std::numeric_limits<int32_t>::max();
    for (int32_t i = 0; const SectorBorder* const b = there->border(i); ++i) {
        if (!b->is_open(SectorBorder::kDrive)) continue;
        const Sector* const beside = b->left.get() == there ? b->right.get() : b->right.get() == there ? b->left.get() : nullptr;
        if (!beside) continue;
        middle_of(beside, &*x, &*y, all);
        const int32_t distance = distance_squared(*x - *goal_x, *y - *goal_y);
        if (distance >= least) continue;
        nearest = beside;
        least = distance;
    }
    return nearest ? nearest->id : -1;
}
bool DriveVehicle::is_full() const { return passengers && seats_of(vehicle()) <= passengers->count + 1; }
bool DriveVehicle::is_busy(KnownVehicle* v) const {
    const auto is_somebody = [&](bool inside) {
        for (const int32_t n : *passengers) if (const KnownUnit* const u = master_mind()->unit(n); u && v->contains(u) == inside) return true;
        return false;
    };
    switch (state) {
    case State::DriverEnters: return !v->contains(driver.get());
    case State::PeopleEnter: return is_somebody(false);
    case State::DriveThere: return v->sector_number() != to;
    case State::PeopleLeave: return is_somebody(true);
    case State::DriveBack: return v->sector_number() != from;
    case State::Park: return v->sector_number() != parking;
    case State::DriverLeaves: return v->contains(driver.get());
    case State::FollowOnFoot: {                   // a fault of the original: busy when he has arrived; no vehicle comes so far
        const KnownSector* const s = driver->sector();
        return s && s->number() == to;
    }
    default: return false;
    }
}
// Who is inside goes with this ride, the others wait for the next one.
void DriveVehicle::find_passengers(KnownVehicle* v) {
    if (passengers) for (int32_t i = 0; i < passengers->count; ++i) {
        const int32_t n = (*passengers)[i];
        if (const KnownUnit* const u = master_mind()->unit(n); u && v->contains(u)) continue;
        append_to(waiting, n);
        passengers->erase(i--);
    }
    delete_array(passengers.get());
    set(passengers, create_numbers());
    const int32_t at_the_wheel = static_cast<const logic::VehicleInfo&>(*v->info).driver;
    for (int32_t i = 0; const int32_t n = v->person(i); ++i) if (n != at_the_wheel) passengers->append(n);
}
void DriveVehicle::fill_again() {
    passengers->clear();
    while (!is_full()) {
        append_to(passengers, (*waiting)[0]);
        waiting->erase(0);
        if (waiting->count) continue;
        delete_numbers(waiting);
        return;
    }
}
bool DriveVehicle::next_state() {
    switch (state) {
    case State::New: state = State::DriverEnters; return true;
    case State::DriverEnters: {
        const int32_t n = static_cast<const logic::VehicleInfo&>(*vehicle()->info).driver;
        if (!n) return false;
        set(driver, master_mind()->unit(n));
        state = passengers ? State::PeopleEnter : State::DriveThere;
        return true;
    }
    case State::PeopleEnter:
        find_passengers(vehicle());
        state = State::DriveThere;
        return true;
    case State::DriveThere: state = passengers ? State::PeopleLeave : State::Park; return true;
    case State::PeopleLeave:
        if (waiting) {
            fill_again();
            state = State::DriveBack;
        } else state = State::Park;
        return true;
    case State::DriveBack: state = State::PeopleEnter; return true;
    case State::Park: state = State::DriverLeaves; return true;
    case State::DriverLeaves: state = State::FollowOnFoot; return false;
    case State::FollowOnFoot: state = State::Done; return true;
    case State::Done: break;
    }
    return false;
}
Command* DriveVehicle::order(Task* t) {
    constexpr int32_t kForLeaving = 150, kForParking = 50, kByCar = 20, kOnFoot = 30; // the last two for each cell of the way
    Bot* const bot = t->bot.get();
    const MasterMind* const m = master_mind();
    const auto to_driver = [&](Command* c) {
        if (driver) c->add(driver.get(), true);   // the original crashes without him
        return c;
    };
    const auto to_passengers = [&](Command* c) {
        for (const int32_t n : *passengers) if (KnownUnit* const u = m->unit(n)) c->add(u, false);
        c->issue();
        return c;
    };
    const auto drive = [&](int32_t sector) { return to_driver(CommandOf<construct_drive_to_sector>::make(bot, t, m->sector(sector))); };
    const auto way = [&](int32_t a, int32_t b) { return m->distance(uint32_t(a), uint32_t(b)); };
    Command* c = nullptr;
    switch (state) {
    case State::DriverEnters:
        patience = std::numeric_limits<int32_t>::max();
        return to_driver(CommandOf<construct_enter_vehicle>::make(bot, t, vehicle()));
    case State::PeopleEnter:
        c = to_passengers(CommandOf<construct_enter_vehicle>::make(bot, t, vehicle()));
        patience = (c->size() + 10) * 10;
        break;
    case State::DriveThere: case State::DriveBack:
        c = drive(state == State::DriveThere ? to : from);
        patience = way(from, to) * kByCar;
        break;
    case State::PeopleLeave:
        c = to_passengers(CommandOf<construct_leave_vehicle>::make(bot, t, vehicle()));
        patience = kForLeaving;
        break;
    case State::Park:
        c = drive(parking);
        patience = way(parking, to) * kByCar;
        break;
    case State::DriverLeaves:
        c = to_driver(CommandOf<construct_leave_vehicle>::make(bot, t, vehicle()));
        patience = kForParking;
        break;
    case State::FollowOnFoot:
        c = to_driver(CommandOf<construct_go_to_sector>::make(bot, t, m->sector(to)));
        patience = way(parking, to) * kOnFoot;
        break;
    default: break;
    }
    return c;
}

// ---- the task --------------------------------------------------------------------------------------------
void DriveTask::construct() {
    construct_as(kTable);
    sector = -1;
    vehicles = {};
    rides = {};
}
void DriveTask::construct_for(int32_t s, const Numbers* with) {
    construct_as(kTable);
    sector = s;
    set(vehicles, copy_numbers(with));
    rides = {};
}
void DriveTask::on_free() {
    base::destroy_object(rides.get());
    delete_array(vehicles.get());
    Own::on_free(this);
}
void DriveTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Sector", sector);
    add_property(names, values, "Vehicles", vehicles.get());
}
int32_t DriveTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    if (place == 1) sector = std::atoi(text);
    else set_numbers(vehicles, text);
    Task::stop();
    return place - 1;
}
bool DriveTask::stop() {
    if (!Own::stop(this)) return false;
    destroy(rides);
    return true;
}
// The number of the driver, 0 when the vehicle belongs to somebody else. A new driver leaves the list of free people.
int32_t DriveTask::choose_driver(const KnownVehicle* v, Numbers* free, int32_t& place) const {
    const int32_t at_the_wheel = static_cast<const logic::VehicleInfo&>(*v->info).driver;
    int32_t chosen = 0;
    if (at_the_wheel) {
        for (place = 0; place < people(); ++place) if ((*assignment)[place] == at_the_wheel) chosen = at_the_wheel;
        return chosen;
    }
    if (v->team()) return 0;
    for (place = 0; place < free->count; ++place) {
        const KnownUnit* const u = master_mind()->unit((*free)[place]);
        if (!u || (u->kind() != int32_t(logic::UnitKind::Biker) && u->kind() != int32_t(logic::UnitKind::RiotSquad))) continue;
        chosen = u->number();
        free->erase(place);
        break;
    }
    return chosen;
}
// First the vehicles are filled, then everybody else waits for the second ride.
void DriveTask::share_out(Numbers* free, int32_t place) {
    for (DriveVehicle* r = first_of<DriveVehicle>(rides.get()); r; r = next_of(r))
        do {
            // A fault of the original: `place` is left over from the search for drivers, and it is not always the beginning.
            if (place >= free->count) break;
            append_to(r->passengers, (*free)[place]);
            free->erase(place);
        } while (!r->is_full());
    while (free->count > 0)
        for (DriveVehicle* r = first_of<DriveVehicle>(rides.get()); r && free->count; r = next_of(r)) {
            append_to(r->waiting, (*free)[0]);
            free->erase(0);
        }
}
bool DriveTask::start() {
    if (!Own::start(this) || sector == -1 || !vehicles) return false;
    set(rides, base::construct_xiii_list(base::kProgram, allocate<NodeList>()));
    Numbers* const free = copy_numbers(assignment.get());
    int32_t place = free->count;
    for (const int32_t n : *vehicles) {
        KnownVehicle* const v = master_mind()->vehicle(n);
        const int32_t driver = v ? choose_driver(v, free, place) : 0;
        if (!driver) continue;
        auto* const r = allocate<DriveVehicle>();
        r->construct(v, driver, sector);
        rides->append(r);
    }
    const bool can_drive = rides->count;
    if (can_drive) share_out(free, place);
    else destroy(rides);
    delete_array(free);
    return can_drive;
}
bool DriveTask::step() {
    if (!Own::step(this)) return false;
    // After a start that found no vehicle the commands are there and the rides are not. The original crashes.
    if (!rides) {
        Task::stop();
        return false;
    }
    DriveVehicle* next;
    for (DriveVehicle* r = first_of<DriveVehicle>(rides.get()); r; r = next) {
        next = next_of(r);
        KnownVehicle* const v = master_mind()->vehicle(r->id);
        if (r->patience > 0) {
            --r->patience;
            if (r->is_busy(v)) continue;
        }
        if (!r->next_state()) {
            base::destroy_object(r);
            continue;
        }
        Command* const c = r->order(this);
        list_of(commands.get()).clear();          // a fault of the original: the orders of all other vehicles as well
        if (c) add(c);
    }
    return true;
}
void DriveTask::notice(KnownUnit* u, Event e, int32_t who) {
    if (e == Event::Attacked) Task::stop();
    Own::notice(this, u, e, who);
}
} // namespace hgn::opponents
