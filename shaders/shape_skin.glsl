// SPDX-License-Identifier: BSD-3-Clause
//
// The skin of each shape (src/shape.cpp's, whose sizes and numbers these
// are), for the glass to follow its rays in. The app writes SHAPE.
#define SHAPE 0

// How far at is from the skin, and in its xyz the way out, not always of
// length 1: xyz, then the distance.
vec4 skinAt(vec3 at) {
#if SHAPE == 0
  float even = kHalf - kRound;
  return vec4(normalize(at - clamp(at, -even, even)), outside(at));
#elif SHAPE == 1
  float far = length(at);
  return vec4(at / max(far, 1e-6), far - 1.15);
#elif SHAPE == 2
  float wide = length(at.xz);
  vec3 across = vec3(at.x, 0.0, at.z) / max(wide, 1e-6);
  vec3 up = vec3(0.0, at.y < 0.0 ? -1.0 : 1.0, 0.0);
  vec2 past = vec2(wide - 0.78, abs(at.y) - 0.86);
  if (past.x > 0.0 && past.y > 0.0) {
    float far = length(past);
    return vec4((across * past.x + up * past.y) / max(far, 1e-6), far - 0.14);
  }
  return vec4(past.x > past.y ? across : up, max(past.x, past.y) - 0.14);
#elif SHAPE == 3
  vec3 from = at - vec3(clamp(at.x, -0.72, 0.72), 0.0, 0.0);
  float far = length(from);
  return vec4(from / max(far, 1e-6), far - 0.74);
#elif SHAPE == 4
  vec3 from = at - vec3(at.xy * 0.92 / max(length(at.xy), 1e-6), 0.0);
  float far = length(from);
  return vec4(from / max(far, 1e-6), far - 0.4);
#elif SHAPE == 5
  const float kSoft = 0.045;
  // A side leans in by its half width as it rises by the whole height.
  const vec2 kSide = vec2(1.95, 1.15) / 2.26385;
  vec3 from = at - vec3(0.0, 1.15, 0.0);
  vec4 sides = vec4(from.x, -from.x, from.z, -from.z) * kSide.x + from.y * kSide.y;
  float base = -0.8 - at.y;
  float most = max(max(max(sides.x, sides.y), max(sides.z, sides.w)), base);
  vec4 share = exp((sides - most) / kSoft);
  float under = exp((base - most) / kSoft);
  float around = share.x + share.y + share.z + share.w;
  float sum = around + under;
  return vec4(vec3((share.x - share.y) * kSide.x, around * kSide.y - under,
                   (share.z - share.w) * kSide.x) / sum,
              most + kSoft * log(sum));
#else
  const float kSoft = 0.045;
  const float kEach = 0.57735027;
  vec3 x = abs(at) * kEach / kSoft;
  vec3 far = kSoft * (x + log(1.0 + exp(-2.0 * x)));
  return vec4(sign(at) * tanh(min(x, 20.0)) * kEach, far.x + far.y + far.z - 0.8);
#endif
}

vec3 outward(vec3 at) { return normalize(skinAt(at).xyz); }

// How far it is from inside to the skin along way.
float crossing(vec3 from, vec3 way) {
#if SHAPE == 4
  // A ring bends away and back: small steps, each as long as nothing is met.
  float far = 0.02;
  for (int i = 0; i < 14; ++i) far += max(-skinAt(from + way * far).w, 0.0);
  return far;
#else
  // The others are convex: from past them back to the skin, Newton's steps
  // never pass it.
#if SHAPE == 0
  vec3 faces = (kHalf - from * sign(way)) / max(abs(way), 1e-5);
  float far = min(faces.x, min(faces.y, faces.z));
  const int kSteps = 4;
#else
  float along = dot(from, way);  // Out of a ball around all of them.
  float far = -along + sqrt(max(along * along + 2.4 - dot(from, from), 0.0));
  const int kSteps = 7;
#endif
  for (int i = 0; i < kSteps; ++i) {
    vec4 skin = skinAt(from + way * far);
    far -= skin.w / max(dot(skin.xyz, way), 0.05);
  }
  return max(far, 0.0);
#endif
}
