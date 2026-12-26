// SPDX-License-Identifier: BSD-3-Clause
//
// The materials' cube and what goes with a model (the user, 2026-12-26: "Usa o
// clangtools e llvm slang compiler"). The light's sums, the relief and the
// shadows are owl::pbr's (`import pbr`); the model's own shaders are inside
// it, in owl::pbr::Renderer.
//
// The phone has no Slang: `owl3d-assets shaders shaders/slang shaders` makes
// the OpenGL ES texts beside this folder, which are committed. The positions
// go out as Vulkan's (pbr::clipOf), and come out of there as OpenGL's again.
import pbr;

static const int kPieces = 240;     // CubeWorld::kPieces.
static const float kSteeper = 1.6;  // The bumps, as the relief is deeper than the pictures'.

struct Piece {
  float4 at;     // Where; w: half its longer side.
  float4 turn;   // Its quaternion.
  float4 color;  // w: 1 for a dot, 0 for a strip.
};

// drawparts.h's World, as cube_world.glsl has it.
struct World {
  column_major float4x4 clip_from_world;
  column_major float4x4 clip_from_view;
  column_major float4x4 world_from_cube;
  column_major float4x4 view_from_world;
  float4 eye;
  float4 to_sun;    // w: the item's opacity.
  float4 sunlight;
  float4 wall[9];
  Piece pieces[kPieces];
  column_major float4x4 sun_from_world;  // -1 to 1, y up; its depth 0 to 1.
  float4 skin;  // x: times the picture's color; y: the relief; z: 0, no shadows; w: pbr::openAt's side.
  float4 shape;
};
[[vk::binding(3)]] ConstantBuffer<World> world;

[[vk::binding(0)]] Sampler2D color_map;   // sRGB.
[[vk::binding(1)]] Sampler2D normal_map;  // x: the face's right; y: its up; z: out.
[[vk::binding(2)]] Sampler2D arm_map;     // Ambient occlusion, roughness, height.
[[vk::binding(4)]] Sampler2D place_map;
[[vk::binding(6)]] Sampler2D layer_map;

// ── The cube of a material (its vertices are cube_cube.vert's) ──

// Its skin has a relief (the user, 2026-12-26: "O pbr ainta meio plano"): each
// pixel follows its ray down to where it meets the heights, and the sun's back
// up.
[shader("fragment")]
float4 wallFragment([[vk::location(0)]] float3 place, [[vk::location(1)]] float3 facing,
                    [[vk::location(2)]] float3 along_u, [[vk::location(3)]] float2 on) : SV_Target {
  float3 even = normalize(facing);
  float3 u = normalize(along_u - even * dot(along_u, even));
  float3 v = cross(even, u);
  float3 to_eye = normalize(world.eye.xyz - place);
  float3 to_sun = world.to_sun.xyz;
  float edge = dot(even, to_eye);

  float2 right = ddx(on);
  float2 down = ddy(on);
  float2 size;
  arm_map.GetDimensions(size.x, size.y);
  // A face is 2 units wide, and one picture. Gone where the skin turns away:
  // its outline is smooth.
  pbr::Relief relief = { on, 0.5 * world.skin.y * smoothstep(0.05, 0.4, edge),
                         pbr::levelOf(right, down, size) };
  float2 met = pbr::reliefAt(arm_map, relief, float3(dot(to_eye, u), dot(to_eye, v), edge));
  float risen = dot(to_sun, even);
  float sun = risen > 0.0 ? 1.0 : 0.0;
  if (risen > 0.0 && world.skin.z > 0.0) {
    sun = pbr::reliefSun(arm_map, relief, met, float3(dot(to_sun, u), dot(to_sun, v), risen));
  }

  // The pictures repeat: past a face's edge comes its other one.
  float2 spot = frac(met);
  float3 arm = arm_map.SampleGrad(spot, right, down).rgb;
  pbr::Skin skin;
  skin.paint = min(pow(color_map.SampleGrad(spot, right, down).rgb, float3(2.2)) * world.skin.x, 0.9);
  skin.even = even;
  // Seen almost edge on, a real bump hides its own far side: the map's tilt
  // fades out there, or it shows as dark dashes.
  skin.normal = pbr::bumped(normal_map.SampleGrad(spot, right, down).xyz,
                            kSteeper * smoothstep(0.0, 0.35, edge), u, v, even);
  skin.rough = clamp(arm.g, 0.05, 1.0);
  skin.metal = 0.0;
  skin.open = pbr::openAt(arm_map, arm.r, spot, right, down, world.skin.w);
  skin.opaque = 1.0;

  pbr::Light light = { to_sun, world.sunlight.rgb, world.wall };
  // Its outline is always on a rounded edge, where the skin turns away from
  // the eye: over the last pixel it fades, and no stairs show.
  float there = smoothstep(0.0, max(1.5 * fwidth(edge), 1e-4), edge);
  return pbr::shown(pbr::lit(skin, light, to_eye, sun, place_map), 1.0) * (there * world.to_sun.w);
}

// ── A model's confetti, as the sun sees it (cube_piece.vert.gles's) ──

struct Seen {
  float4 clip : SV_Position;
  [[vk::location(0)]] float3 spot;  // On the piece; z: how far from the sun, 0 to 1.
  [[vk::location(1)]] nointerpolation float dot;
};

float3 turned(float4 turn, float3 at) {
  return at + 2.0 * cross(turn.xyz, cross(turn.xyz, at) + turn.w * at);
}

[shader("vertex")]
Seen sunPieceVertex(int corner : SV_VulkanVertexID, int which : SV_VulkanInstanceID) {
  static const float2 kCorners[6] = { float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0),
                                      float2(-1.0, 1.0), float2(1.0, -1.0), float2(1.0, 1.0) };
  Piece piece = world.pieces[which];
  float2 spot = kCorners[corner];
  float2 size = piece.at.w * float2(1.0, lerp(0.58, 1.0, piece.color.w));
  float3 place = piece.at.xyz + turned(piece.turn, float3(spot * size, 0.0));
  float4 seen = mul(world.sun_from_world, float4(place, 1.0));
  Seen to;
  to.clip = pbr::sunClip(seen);
  to.spot = float3(spot, seen.z);
  to.dot = piece.color.w;
  return to;
}

// Past a dot's edge there is nothing: as far as can be, which the depth test
// refuses. OpenGL ES has none of Slang's discard.
[shader("fragment")]
float4 sunPieceFragment(Seen from, out float depth : SV_Depth) : SV_Target {
  bool past = from.dot > 0.5 && dot(from.spot.xy, from.spot.xy) > 1.0;
  depth = past ? 1.0 : from.spot.z;
  return pbr::packed(from.spot.z);
}

// ── A model's picture, over the place (its vertices are cube_ground.vert's) ──

[shader("fragment")]
float4 layerFragment([[vk::location(0)]] float2 at) : SV_Target {
  return layer_map.SampleLevel(0.5 + 0.5 * at, 0.0);
}
