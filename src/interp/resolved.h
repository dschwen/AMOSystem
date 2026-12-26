// The program resolved (interp/resolved.cpp): what the tokens at an address
// say, found once in a run and kept: an expression as a tree of its typed
// operations, an instruction as the function it calls.
//
// The tokens stay the program. The cache is only looked up by the address of
// the program pointer, so jumps, Resume, an instruction started again by the
// garbage collection and the instructions that read their own parameters all
// go on as they do on the tokens; what cannot be resolved is run from them.
// (Not on the Amiga, whose memory is for the programs.)
#pragma once

#include "interp/interp.h"

#if !defined(__mc68000__)
#include "runtime/library_call.h"

namespace amos::interp {

struct Node;            // an operand or an operation

struct Expression {
    const Node *root;
    uint32_t after;     // the program pointer after it (past a closing parenthesis)
    uint16_t end;       // the token that ended it
};

// The expression at the program pointer (nullptr: not resolved)
const Expression *resolved_expression();
Value value_of(const Expression &e);

// The instruction at the program pointer (at its token) run, if it is
// resolved: the program pointer after it, or where it jumped
bool run_resolved();

// All of it forgotten: a program starts, or goes on after another one ran
void forget_resolved();

// ---- what the tree shares with the evaluation of the tokens ----

// eval.cpp
Value apply(uint16_t op, Value a, Value b);     // a (op) b
Value negated(Value v);
Value function(uint16_t t);                     // the function of token t, its parameters at pc
int32_t add(int32_t a, int32_t b);
int32_t subtract(int32_t a, int32_t b);
int32_t multiply(int32_t a, int32_t b);
int32_t divide(int32_t a, int32_t b);
int32_t modulo(int32_t a, int32_t b);

// vars.cpp
Value read_slot(ContextCursor at, uint8_t type);
Value converted(Value v, uint8_t type);
void store(ContextCursor at, const Value &v);

// params.cpp: the parameters a routine's collector evaluates, if they are
// only integers and strings, or only floats
bool plain_parameters(TokenTable table, uint16_t t, host::RoutineArg routine, int &count, bool &floats);

} // namespace amos::interp
#endif
