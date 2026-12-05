// srv_effect_spec.h - the data model of a data-driven effect (epic 0561 follow-up): what a JSON file says, with
// nothing about the device. Three types today:
//   SP_HALO  the head-selected unit's halo (the first spec; the old HaloParams as data)
//   SP_RING  a ring wave around a unit (textured or solid), driven by keyframes (feet -> waist -> head)
//   SP_AURA  the aura layers of the selected unit (solid annuli; the member rings reuse SP_RING)
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The registry (srv_effect_registry.h) turns JSON files into these; the renderers consume them. Nothing here
// touches D3D, the game or the feed: a spec is plain data, so a test can build one without a device.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace srveffects {

enum class EffectType
{
	kHalo = 0,       // the selected unit's ring above the head (the old SPHeadHalo)
	kRingWave = 1,   // a ring that rises from the feet, expands, shrinks and fades (promotion effects)
	kGroundAura = 2, // the selected unit's aura layers (ground annuli)
};

// One keyframe of a ring wave: t in [0, 1], height as a fraction of the model height, scale against the ring's
// base radius, alpha against the spec's own alpha.
struct RingKeyframe
{
	float t = 0.0f;
	float height = 0.0f;
	float scale = 1.0f;
	float alpha = 1.0f;
};

struct RingSpec
{
	// geometry
	float radius = 26.0f;    // world units at scale 1 (the halo default: a hex is about 64 wide)
	float height = 12.0f;    // world units above the ground point
	float width = 0.35f;     // the band's half width as a fraction of the radius
	int segments = 96;       // annulus segments (8..512)
	int sprites = 0;         // > 0: billboard sprites instead of an annulus (the halo's look)

	// appearance
	float rgba[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	bool textured = false;   // sample texture; false: a solid annulus with rgba
	std::string texture;     // path relative to the effects folder (only when textured)
	bool additive = true;    // additive blending; false: straight alpha
	bool depthTest = true;   // false: drawn over the unit (the old halo's late pass)

	// animation: empty cycle = static
	float loopMs = 0.0f;
	std::vector<RingKeyframe> cycle;
};

struct AuraLayerSpec
{
	float rgba[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	float height = 0.0f;   // 0..1 of the model height (feet -> waist, evenly spaced by the registry)
	float radius = 0.0f;  // world units; 0 = the ring spec's radius (the preview tool uses it)
};

struct EffectSpec
{
	int32_t id = 0;
	EffectType type = EffectType::kHalo;
	std::string typeName;    // the JSON's "type" as written (SP_HALO, SP_RING, ...)
	std::string promotion;   // the unit promotion that attaches it (SP_RING / SP_AURA)
	bool selectedOnly = true; // SP_AURA: show only while the unit is selected (true today)
	RingSpec ring;             // SP_HALO / SP_RING
	std::vector<AuraLayerSpec> layers; // SP_AURA
};

}  // namespace srveffects
