#pragma once
// Shared build-time ABI. Each operation has a fixed five-byte jump in the
// runtime entry table. Branches and user calls are lowered by the emitter.
#define ORKU_OPS(X) \
 X(Enter) X(Leave) X(Literal) X(Text) X(Copy) X(Binary) X(Neg) X(Format) \
 X(Collection) X(Put) X(Get) X(Address) X(Store) X(Read) X(Print) X(Stop) \
 X(Wait) X(Builtin) X(Unhandled) X(Iter) X(Advance) X(BeginTry) X(EndTry) X(Raise) X(Spawn) X(TaskDone) X(Join)
#define ENUM(name) name,
enum Op { ORKU_OPS(ENUM) Label, JumpTo, IfZero, IfOk, Call, Ret };
#undef ENUM

enum Kind { Unit, Bool, String, Float, Duration, List, Record, Range,
            I8=8, I16=16, I32=32, I64=64, U8=108, U16=116, U32=132, U64=164 };
enum Math { Add, Sub, Mul, Div, Rem, Equal, NotEqual, Less, LessEq, Greater, GreaterEq, Span };
enum Library { Length, ParseInt, ReadFile, Abs, Min, Max, Present, ValueOr, Upper, LowerCase, CharAt, Contains, Trim, Sign, Now, Exists, CreateFile, JsonValid, JsonQuote };
struct Args {
    int dst, a, b, mode;
    __UINT64_TYPE__ imm;
    const char* path;
    int line, col;
};
struct Cell {
    __UINT64_TYPE__ bits, end;
    struct Block* heap;
    Cell* ref;
    int kind, failed;
};
static_assert(sizeof(Cell)==40 && sizeof(Args)==40);
