#pragma once

// Sine, cosine and the like that come out the same to the last bit on every system. The C library's differ in their last
// digit from one system to another, which is enough to send a ridden run (a ghost, a replay, a party's race) another way
// after a while. So whatever reaches a rider, or what moves on a course, uses these. sqrt, fmod, floor and plain arithmetic
// are exact everywhere and need no stand-in.
namespace ssx::same {

float Sin(float x);
float Cos(float x);
float Atan2(float y, float x);
float Hypot(float x, float y);
float Exp(float x);
float Log(float x);

}  // namespace ssx::same
