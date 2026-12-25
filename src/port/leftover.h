#pragma once
// Which functions of the original program still run? HGN_LEFTOVER=FILE overwrites all machine code of the original with stop instructions,
// except the jumps into ours. A function that runs all the same is put back and noted, so the game goes on. HGN_LEFTOVER_LIST names the
// list of functions (tools/port_inventory.py --out). When FILE stays empty in every mission, no original code is needed any more.
namespace hgn::port {
void watch_leftovers();                           // after all functions are connected, before the game starts
void write_leftovers();
} // namespace hgn::port
