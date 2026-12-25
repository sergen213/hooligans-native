#pragma once
// Texts that the developers could show for a thing. `out` is a buffer of the game that is large enough.
#include "logic/parts.h"
#include <string>

namespace hgn::logic {
void write_text(char* out, const std::string&);
void describe_unit(const Unit*, char* out);
void describe_police(const Police*, char* out);
void describe_chick(const Chick*, char* out);
void describe_hooligan(const Hooligan*, char* out);
void describe_record(const ThingInfo*, char* out);
void describe_unit_record(const UnitInfo*, char* out);
void describe_leader_record(const LeaderInfo*, char* out);
void describe_container_record(const ContainerInfo*, char* out);
void describe_building_record(const BuildingInfo*, char* out);
void describe_pub_record(const PubInfo*, char* out);
void describe_store_record(const ShackInfo*, char* out);
} // namespace hgn::logic
