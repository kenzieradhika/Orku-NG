#pragma once
// Shared build-time ABI. Each operation has a fixed five-byte jump in the
// runtime entry table. Branches and user calls are lowered by the emitter.
#define ORKU_OPS(X) \
 X(Enter) X(Leave) X(Literal) X(Text) X(Copy) X(Binary) X(Neg) X(Format) \
 X(Collection) X(Put) X(Get) X(Address) X(Store) X(Load) X(Read) X(Print) X(Stop) \
 X(Wait) X(Builtin) X(Unhandled) X(Iter) X(Advance) X(InitArgs)
#define ENUM(name) name,
enum Op { ORKU_OPS(ENUM) Label, JumpTo, IfZero, IfOk, Call, Ret };
#undef ENUM

enum Kind { Unit, Bool, String, Float, Duration, List, Record, Range,
            I8=8, JsonNull=9, Json=10, I16=16, I32=32, I64=64,
            U8=108, U16=116, U32=132, U64=164 };
enum Math { Add, Sub, Mul, Div, Rem, Equal, NotEqual, Less, LessEq, Greater, GreaterEq, Span };
enum Library { Length, ParseInt, ReadFile, Abs, Min, Max, ToString, FileExists,
               FileWrite, FileAppend, TimeNow, TimeMonotonic, TextTrim, TextUpper,
               TextLower, TextContains, TextStarts, TextEnds, TextSplit, TextJoin,
               TextReplace, Gcd, Lcm, Sign, ListReverse, ListAppend, ListSlice,
               ListSortInt, ListSortString, ListContains, PathJoin, PathDirname,
               PathBasename, PathExt, PathIsAbs, OsEnv, OsCwd, HexEncode, HexDecode,
               FileRemove, Base64Encode, Base64Decode, UrlEncode, UrlDecode,
               TextIndexOf, TextCount, TextChars, ListConcat, ListSum, ListFlatten,
               ListUnique, ListIndexOf, MathPowInt, MathIsqrt, TextRepeat, FileIsDir,
               FileSize, FileRename, TextSlice, TextLines, FileMkdir, FileRemoveDir,
               FileListDir, JsonParse, JsonStringify, JsonKind, JsonGet, JsonAt, JsonLen,
               JsonHas, JsonAsString, JsonAsInt, JsonAsFloat, JsonAsBool,
               FileCopy, FileLines, TextPadStart, TextPadEnd, TextWords,
               MathFloor, MathCeil, MathRound, MathTrunc, MathSqrt, MathClamp, MathPow,
               TimeNowSeconds, TimeSleep, TimeIso, TimeParseIso,
               TextTrimStart, TextTrimEnd, TextReplaceFirst, TextReplaceAll, TextNormalize,
               TextCompare, TextEqualsIgnoreCase, TextSplitLines,
               ListMin, ListMax, ListInsert, ListRemoveAt, ListChunk, ListSortFloat,
               ListSortIntDesc, ListSortStringDesc, ListSortFloatDesc, ListBinarySearch,
               OsArgs, OsSetEnv, OsUnsetEnv, OsChdir,
               RandomSeed, RandomBool, RandomInt, RandomFloat, FileWalk, FileGlob };
struct Args {
    int dst, a, b, mode;
    unsigned long imm;
    const char* path;
    const char* source;
    int line, col, c;
};
struct Cell {
    unsigned long bits, end;
    struct Block* heap;
    Cell* ref;
    int kind, failed;
};
static_assert(sizeof(Cell)==40 && sizeof(Args)==56);
