#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

/// Boolean type.
typedef bool b8;
/// 32-bit boolean type.
typedef uint32_t b32;

/// 8-bit unsigned integer.
typedef uint8_t u8;
/// 16-bit unsigned integer.
typedef uint16_t u16;
/// 32-bit unsigned integer.
typedef uint32_t u32;
/// 64-bit unsigned integer.
typedef uint64_t u64;

/// 8-bit signed integer.
typedef int8_t i8;
/// 16-bit signed integer.
typedef int16_t i16;
/// 32-bit signed integer.
typedef int32_t i32;
/// 64-bit signed integer.
typedef int64_t i64;

/// 32-bit floating-point value.
typedef float f32;
/// 64-bit floating-point value.
typedef double f64;

/// Two-component floating-point vector.
typedef glm::vec2 vec2;
/// Three-component floating-point vector.
typedef glm::vec3 vec3;
/// Four-component floating-point vector.
typedef glm::vec4 vec4;

/// Two-component signed integer vector.
typedef glm::ivec2 ivec2;
/// Three-component signed integer vector.
typedef glm::ivec3 ivec3;
/// Four-component signed integer vector.
typedef glm::ivec4 ivec4;

/// Two-component unsigned integer vector.
typedef glm::uvec2 uvec2;
/// Three-component unsigned integer vector.
typedef glm::uvec3 uvec3;
/// Four-component unsigned integer vector.
typedef glm::uvec4 uvec4;

/// 2x2 floating-point matrix.
typedef glm::mat2 mat2;
/// 3x3 floating-point matrix.
typedef glm::mat3 mat3;
/// 4x4 floating-point matrix.
typedef glm::mat4 mat4;

/// Quaternion.
typedef glm::quat quat;

/// Two-component boolean vector.
typedef glm::bvec2 bvec2;
/// Three-component boolean vector.
typedef glm::bvec3 bvec3;
/// Four-component boolean vector.
typedef glm::bvec4 bvec4;

/// Two-component double-precision vector.
typedef glm::dvec2 dvec2;
/// Three-component double-precision vector.
typedef glm::dvec3 dvec3;
/// Four-component double-precision vector.
typedef glm::dvec4 dvec4;
