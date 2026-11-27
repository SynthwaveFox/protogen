// Expressions.h: the list of face expressions.
// It lives in its own file because Arduino writes declarations for every function near
// the top of ProtoFace.ino, and those need this type to exist already.
#pragma once
#include <stdint.h>

enum Expr : uint8_t { EX_NEUTRAL, EX_HAPPY, EX_ANGRY, EX_SAD, EX_SURPRISED, EX_LOVE, EX_MUSIC, EX_COUNT };
const char* const EXPR_NAMES[EX_COUNT] = { "NEUTRAL", "HAPPY", "ANGRY", "SAD", "SURPRISED", "LOVE", "MUSIC" };
