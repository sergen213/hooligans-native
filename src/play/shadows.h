#pragma once
// Shadows of houses, vehicles and people, which the original does not have; it only knows a dark spot under people. They change nothing but
// the picture. Trees, lamps, benches and fences keep the shadows that are painted on the ground.
namespace hgn::play::shadows {
void install();                                   // from now on they are drawn, instead of the dark spots
void forget();                                    // the things of a mission are destroyed
} // namespace hgn::play::shadows
