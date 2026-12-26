// The program resolved (interp/resolved.h): the tokens parsed into trees,
// the cache of them, and what the nodes of a tree do.

#include "interp/resolved.h"

#if !defined(__mc68000__)
#include "runtime/glue.h"

#include <stdlib.h>
#include <string.h>

using namespace amos;

namespace amos::host {
void poll(bool waiting = false);
}

namespace amos::interp {

constexpr uint8_t Unknown = 0xFF;           // a type only its evaluation tells
constexpr uint8_t FArray = 1 << 6;
constexpr int MaxParameters = 10;

struct Node {
    Value (*value)(const Node &);
    uint32_t (*word)(const Node &);         // as an instruction's parameter: a float made an integer
    host::LibraryCall call;                 // a library function
    const Node *a, *b;                      // an operator's operands
    const Node *const *list;                // a function's parameters, an array's indices
    uint32_t at, after;                     // in the program: where it (or its parameters) starts, what is after it
    Value constant;
    int32_t slot;                           // a variable's place from VarLoc or VarGlo
    uint16_t token;                         // the operator, the function
    uint8_t type, count, flags;
    bool global, floats;
};

namespace {

// ---- memory ----------------------------------------------------------------------

// The trees' memory: blocks, all released together
struct Block {
    Block *next;
};
constexpr size_t BlockSize = 64 * 1024;
Block *blocks;
size_t used = BlockSize;

void *memory(size_t size)
{
    size = (size + 15) & ~size_t(15);
    if (size > BlockSize - used) {
        Block *b = static_cast<Block *>(malloc(BlockSize));
        if (!b)
            return nullptr;
        b->next = blocks;
        blocks = b;
        used = 16;
    }
    void *at = reinterpret_cast<uint8_t *>(blocks) + used;
    used += size;
    memset(at, 0, size);
    return at;
}

// By address: a page of entries for each 4K of the program, one for each word. An address is looked up
// either as an expression's start or as an instruction's
constexpr uint32_t PageBits = 12, PageEntries = 1 << (PageBits - 1);
struct Page {
    Page *next;
    uint32_t number;
    const void *expressions[PageEntries], *instructions[PageEntries];     // (NotResolved: it was tried)
};
Page *pages[1 << (32 - PageBits)];
Page *used_pages;
const char NotResolved = 0;

[[gnu::noinline]] Page *new_page(uint32_t number)
{
    Page *p = pages[number] = static_cast<Page *>(calloc(1, sizeof(Page)));
    if (p) {
        p->number = number;
        p->next = used_pages;
        used_pages = p;
    }
    return p;
}
inline Page *page_of(uint32_t at)
{
    Page *p = pages[at >> PageBits];
    return p ? p : new_page(at >> PageBits);
}
uint32_t entry_of(uint32_t at) { return at >> 1 & (PageEntries - 1); }

inline const IData &data() { return *ptr<const IData>(encode_data_zone(ctx().a5)); }

// ---- what the nodes do --------------------------------------------------------------

Value value(const Node *n) { return n->value(*n); }
uint32_t word(const Node *n) { return n->word(*n); }

// (for the types known: a word is all of an integer; the word of another value)
Value value_of_word(const Node &n) { return {TInt, n.word(n), 0}; }
uint32_t word_of_value(const Node &n)
{
    Value v = n.value(n);
    return kind(v) == TFloat ? to_integer(v).v1 : v.v1;
}

Value constant(const Node &n) { return n.constant; }
uint32_t constant_word(const Node &n) { return n.constant.v1; }

uint32_t place_word(const Node &n)
{
    const IData &d = data();
    return (n.global ? d.VarGlo : d.VarLoc) + uint32_t(n.slot);
}
ContextCursor place(const Node &n) { return decode_context_cursor(place_word(n)); }
uint32_t variable_word(const Node &n) { return *ptr<const be_u32>(place_word(n)); }
Value variable(const Node &n) { return read_slot(place(n), n.type); }

// An array's element, as array_element (vars.cpp) finds it from the tokens
ContextCursor element(const Node &n)
{
    ContextCursor slot = place(n);
    ContextCursor block = decode_context_cursor(peek_l(slot));
    if (!block)
        error(ENonDim);
    if (byte_at(block) != n.count) {        // (as many indices as the array has dimensions)
        pc() = decode_context_cursor(n.at);
        return array_element(slot);
    }
    uint8_t shift = byte_at(block, 1);
    ContextCursor limits = block + 2;
    uint32_t index = 0;
    for (int i = 0;; limits += 4) {
        uint32_t x = word(n.list[i]);
        if (x > peek_w(limits))
            fon_call();
        if (++i == n.count)
            return limits + 4 + ((index + x) << shift);
        index += (x & 0xFFFF) * peek_w(limits + 2);
    }
}
uint32_t element_word(const Node &n) { return peek_l(element(n)); }
Value element_value(const Node &n) { return read_slot(element(n), n.type); }

Value minus(const Node &n) { return negated(value(n.a)); }
uint32_t minus_word(const Node &n) { return 0u - word(n.a); }
uint32_t not_word(const Node &n) { return ~word(n.a); }

Value operation(const Node &n)
{
    Value a = value(n.a);
    return apply(n.token, a, value(n.b));
}

// The operators of integers
template <int32_t (*F)(int32_t, int32_t)> uint32_t integers(const Node &n)
{
    int32_t a = int32_t(word(n.a));
    return uint32_t(F(a, int32_t(word(n.b))));
}
int32_t bit_and(int32_t a, int32_t b) { return a & b; }
int32_t bit_or(int32_t a, int32_t b) { return a | b; }
int32_t bit_xor(int32_t a, int32_t b) { return a ^ b; }
int32_t equal(int32_t a, int32_t b) { return -(a == b); }
int32_t different(int32_t a, int32_t b) { return -(a != b); }
int32_t less(int32_t a, int32_t b) { return -(a < b); }
int32_t greater(int32_t a, int32_t b) { return -(a > b); }
int32_t less_or_equal(int32_t a, int32_t b) { return -(a <= b); }
int32_t greater_or_equal(int32_t a, int32_t b) { return -(a >= b); }

// (pointers in initialised data: aligned, for macOS's linker)
#pragma pack(push, 8)
struct IntegerOperator {
    uint16_t token;
    uint32_t (*word)(const Node &);
};
#pragma pack(pop)
const IntegerOperator integer_operators[] = {
    {op::Plus, integers<add>},          {op::Minus, integers<subtract>},   {op::Multiply, integers<multiply>},
    {op::Divide, integers<divide>},     {op::Modulo, integers<modulo>},    {op::And, integers<bit_and>},
    {op::Or, integers<bit_or>},         {op::Xor, integers<bit_xor>},      {op::Equal, integers<equal>},
    {op::Different1, integers<different>}, {op::Different2, integers<different>}, {op::Less, integers<less>},
    {op::Greater, integers<greater>},   {op::LessEqual1, integers<less_or_equal>},
    {op::LessEqual2, integers<less_or_equal>}, {op::GreaterEqual1, integers<greater_or_equal>},
    {op::GreaterEqual2, integers<greater_or_equal>},
};

// A library function called with its parameters, the program pointer after them
uint64_t call(const Node &n)
{
    uint32_t p[MaxParameters];
    for (int i = 0; i < n.count; i++) {
        if (n.floats) {
            Value v = value(n.list[i]);
            p[i] = kind(v) == TInt ? to_float(v).v1 : v.v1;
        } else {
            p[i] = word(n.list[i]);
        }
    }
    pc() = decode_context_cursor(n.after);
    return n.call(p);
}
uint32_t call_word(const Node &n) { return uint32_t(call(n)); }
Value call_value(const Node &n) { return {n.type, uint32_t(call(n)), 0}; }
Value call_double(const Node &n)
{
    uint64_t v = call(n);
    return {TFloat, uint32_t(v >> 32), uint32_t(v)};
}

// A function that reads its own parameters
Value from_tokens(const Node &n)
{
    pc() = decode_context_cursor(n.at);
    return function(n.token);
}

// ---- the tokens parsed --------------------------------------------------------------

struct Parser {
    ContextCursor at;
    bool failed = false;

    const Node *fail()
    {
        failed = true;
        return nullptr;
    }

    uint16_t peek() const { return peek_w(at); }
    uint16_t next()
    {
        uint16_t t = peek_w(at);
        at += 2;
        return t;
    }

    Node *node(uint8_t type, Value (*value)(const Node &), uint32_t (*word)(const Node &))
    {
        Node *n = static_cast<Node *>(memory(sizeof(Node)));
        if (!n) {
            failed = true;
            return nullptr;
        }
        n->type = type;
        n->value = value;
        n->word = word;
        return n;
    }

    // count expressions, each after a token (but the first one, if not after_token)
    const Node *const *list(int count, bool after_token)
    {
        auto **to = static_cast<const Node **>(memory(sizeof(Node *) * size_t(count)));
        if (!to)
            failed = true;
        for (int i = 0; i < count && !failed; i++) {
            if (i || after_token)
                at += 2;
            uint16_t end;
            to[i] = expression(end);
        }
        return to;
    }

    // As evaluate(): the operators of a higher priority, past a closing parenthesis
    const Node *expression(uint16_t &end)
    {
        const Node *n = climb(op::None);
        end = peek();
        if (end == tk::Par2)
            at += 2;
        return n;
    }

    const Node *climb(uint16_t priority)
    {
        const Node *a = operand();
        while (!failed) {
            uint16_t t = peek();
            if (t <= priority)
                return a;
            at += 2;
            const Node *b = climb(t);
            if (failed)
                break;
            Node *n;
            if (a->type == TInt && b->type == TInt && t != op::Power) {
                n = node(TInt, value_of_word, nullptr);
                for (const IntegerOperator &i : integer_operators)
                    if (n && i.token == t)
                        n->word = i.word;
                if (!n || !n->word)
                    return fail();
            } else {
                // (what an operator gives: a comparison and the bits' ones an integer, a sum of known types
                // the float or the string they are)
                uint8_t type = Unknown;
                if (t < op::Plus || t == op::Modulo)
                    type = TInt;
                else if (a->type != Unknown && b->type != Unknown)
                    type = a->type == TString ? TString : TFloat;
                n = node(type, operation, word_of_value);
                if (!n)
                    return nullptr;
            }
            n->a = a;
            n->b = b;
            n->token = t;
            a = n;
        }
        return nullptr;
    }

    const Node *operand()
    {
        bool negative = false;
        uint16_t t;
        while ((t = next()) & 0x8000)
            negative = true;
        const Node *n = simple(t);
        if (failed || !negative)
            return n;
        Node *m = n->type == TInt ? node(TInt, value_of_word, minus_word) : node(n->type, minus, word_of_value);
        if (m)
            m->a = n;
        return m;
    }

    const Node *simple(uint16_t t)
    {
        switch (t) {
        case tk::Var:
            return variable();
        case tk::Ent:
        case tk::Hex:
        case tk::Bin:
            return constant(TInt, integer_constant);
        case tk::Fl:
            return constant(TFloat, float_constant);
        case tk::DFl:
            return constant(TFloat, double_constant);
        case tk::Ch1:
        case tk::Ch2:
            return constant(TString, string_constant);
        // (Not takes all of the expression that follows, and its closing parenthesis: the one that began
        // before it goes on after that, as with the tokens)
        case tk::Par1: {
            uint16_t end;
            return expression(end);
        }
        case tk::Not: {
            uint16_t end;
            const Node *a = expression(end);
            if (failed || a->type == TString)
                return fail();
            Node *n = node(TInt, value_of_word, not_word);
            if (n)
                n->a = a;
            return n;
        }
        case 0:
        case tk::DP:
        case tk::Vir:
        case tk::PVir:
        case tk::Dieze:
        case tk::Par2:
        case tk::Bra1:
        case tk::Bra2:
        case tk::To:
            return fail();
        }
        return function_call(t);
    }

    const Node *constant(uint8_t type, Value (*read)())
    {
        ContextCursor back = pc();
        pc() = at;
        Value v = read();
        at = pc();
        pc() = back;
        Node *n = node(type, interp::constant, type == TFloat ? word_of_value : constant_word);
        if (n)
            n->constant = v;
        return n;
    }

    // A variable, past its token: its slot, and an array's indices
    Node *variable()
    {
        int16_t offset = int16_t(next());
        uint8_t length = next_cursor_byte(at), flags = next_cursor_byte(at), type = flags & 0x0F;
        at += length;
        if (type > TString)
            return const_cast<Node *>(fail());
        Node *n = flags & FArray ? node(type, element_value, type == TInt ? element_word : word_of_value)
                                 : node(type, interp::variable, type == TInt ? variable_word : word_of_value);
        if (!n)
            return nullptr;
        n->flags = flags;
        n->global = offset < 0;
        n->slot = offset < 0 ? 1 - offset : 2 + offset;
        n->at = encode_context_cursor(at);
        if (!(flags & FArray))
            return n;
        if (peek() != tk::Par1)
            return const_cast<Node *>(fail());
        // (its parentheses may be empty: Match(a(0),...) gives one index)
        const Node *indices[MaxParameters];
        for (uint16_t end = 0; end != tk::Par2; n->count++) {
            uint16_t t = next();
            if ((t != tk::Par1 && t != tk::Vir) || n->count == MaxParameters)
                return const_cast<Node *>(fail());
            const Node *i = expression(end);
            if (failed || i->type == TString)
                return const_cast<Node *>(fail());
            indices[n->count] = i;
        }
        auto **list = static_cast<const Node **>(memory(sizeof(Node *) * n->count));
        if (!list)
            return const_cast<Node *>(fail());
        memcpy(list, indices, sizeof(Node *) * n->count);
        n->list = list;
        return n;
    }

    // The library function of token t of the table (function: its function's routine, else its
    // instruction's) made n's call, if the glue of its routine is only the call of a C++ function with
    // the parameters collected
    bool library(Node &n, TokenTable table, uint16_t t, bool function, uint8_t &result)
    {
        using host::detail::require_guest;
        host::detail::IdentityDataMemory data;
        int32_t jump = int16_t(require_guest(data.load_be16(table + int16_t(t))));
        uint32_t code = require_guest(data.load_be32(table + (jump - LB_Size - (function ? 4 : 0))));
        host::RoutineArg routine = host::decode_routine(code);
        int count;
        if (!plain_parameters(table, t, routine, count, n.floats) || count > MaxParameters)
            return false;
        const host::GlueEntry *g = host::glue_entry(routine);
        if (!g || g->kind != host::GlueKind::libcall || g->a1 != count || !g->binding.library)
            return false;
        n.call = g->binding.library;
        n.count = uint8_t(count);
        result = uint8_t(g->a2);
        return true;
    }

    const Node *function_call(uint16_t t)
    {
        uint32_t start = encode_context_cursor(at);
        TokenTable table = guest_cursor(ctx().a4);
        uint16_t token = t;
        ContextCursor parameters = at;
        bool own = true;                        // a table of its own kind, not AMOS 1.3's
        if (t == tk::Ext) {
            uint8_t number = byte_at(at);
            own = int8_t(byte_at(at, 1)) < 0 && number < 26;
            if (own) {
                table = guest::abi::AddressCodec::decode<const guest::Byte>(idata().AdTokens[number]);
                token = peek_w(at + 2);
                parameters = at + 4;
            }
        }
        Node *n = node(Unknown, from_tokens, word_of_value);
        if (!n)
            return nullptr;
        uint8_t result;
        if (own && library(*n, table, token, true, result) && (n->count ? peek_w(parameters) == tk::Par1
                                                                        : peek_w(parameters) != tk::Par1)) {
            constexpr uint8_t Int = 0, Float = 1, String = 2, Double = 4;
            if (result != Int && result != Float && result != String && result != Double)
                return fail();
            at = parameters;
            n->list = list(n->count, true);
            n->after = encode_context_cursor(at);
            n->type = result == Double ? TFloat : result;
            n->value = result == Double ? call_double : result == Int ? value_of_word : call_value;
            n->word = result == Int ? call_word : word_of_value;
            return failed ? nullptr : n;
        }
        // as the tokens are: the function, then its parameters in parentheses
        n->at = start;
        n->token = t;
        at = skip_token(t, at);
        if (t == tk::Fn)
            at = skip_token(tk::Var, at + 2);
        if (peek() == tk::Par1) {
            int depth = 0;
            do {
                uint16_t in = next();
                if (!in)
                    return fail();
                depth += (in == tk::Par1) - (in == tk::Par2);
                at = skip_token(in, at);
            } while (depth);
        }
        n->after = encode_context_cursor(at);
        return n;
    }
};

inline bool ready()
{
    // (not in direct mode, whose line and strings go away, nor under the monitor, which evaluates texts of
    // its own)
    const IData &d = data();
    return !d.Direct && !d.Mon_Base && encode_context_cursor(ctx().a4) == d.AdTokens[0];
}

} // namespace

[[gnu::noinline]] static const void *resolve_expression(ContextCursor at)
{
    Parser parser{at};
    uint16_t end;
    const Node *root = parser.expression(end);
    auto *e = parser.failed ? nullptr : static_cast<Expression *>(memory(sizeof(Expression)));
    if (!e)
        return &NotResolved;
    *e = {root, encode_context_cursor(parser.at), end};
    return e;
}

const Expression *resolved_expression()
{
    if (!ready())
        return nullptr;
    uint32_t at = encode_context_cursor(pc());
    Page *p = page_of(at);
    if (!p)
        return nullptr;
    const void *&found = p->expressions[entry_of(at)];
    if (!found)
        found = resolve_expression(pc());
    return found == &NotResolved ? nullptr : static_cast<const Expression *>(found);
}

Value value_of(const Expression &e) { return value(e.root); }

// ---- instructions ------------------------------------------------------------------------

namespace {

struct Instruction {
    // (nothing is read from it after the call of an instruction: another program may have run in it, and
    // the trees been forgotten)
    void (*run)(const Instruction &);
    const Node *node;           // the variable assigned to; the call
    const Node *value;          // what is assigned
    void (*routine)();
    uint32_t after;
};

// Var = expression (vars.cpp assign)
void assign_integer(const Instruction &i)
{
    uint32_t v = word(i.value);
    uint8_t *slot = ptr<uint8_t>(place_word(*i.node));
    poke_w(slot - 2, uint16_t(0x0400 | i.node->flags));
    poke_l(slot, v);
    pc() = decode_context_cursor(i.after);
}
void assign_value(const Instruction &i)
{
    Value v = converted(value(i.value), i.node->type);
    ContextCursor at = place(*i.node);
    poke_w(at - 2, uint16_t((kind(v) == TFloat && int8_t(idata().MathFlags) < 0 ? 0x0800 : 0x0400) | i.node->flags));
    store(at, v);
    pc() = decode_context_cursor(i.after);
}
void assign_element(const Instruction &i)
{
    ContextCursor at = element(*i.node);
    store(at, converted(value(i.value), i.node->type));
    pc() = decode_context_cursor(i.after);
}

void call_library(const Instruction &i) { call(*i.node); }

// An instruction that reads the program itself: its function, without the registers of the glue
void call_routine(const Instruction &i)
{
    host::poll();
    pc() = decode_context_cursor(i.after);
    i.routine();
}

void nothing(const Instruction &i) { pc() = decode_context_cursor(i.after); }

[[gnu::noinline]] const Instruction *resolve(ContextCursor at)
{
    Parser parser{at};
    uint16_t t = parser.next();
    auto *i = static_cast<Instruction *>(memory(sizeof(Instruction)));
    if (!i)
        return nullptr;
    if (t == tk::Var) {
        const Node *to = i->node = parser.variable();
        parser.at += 2;             // the equal sign
        uint16_t end;
        if (!parser.failed)
            i->value = parser.expression(end);
        // (a type with other flags than an array's: converted by all of them, from the tokens)
        if (parser.failed || (to->flags & ~FArray) != to->type)
            return nullptr;
        if (parser.peek() == tk::DP)
            parser.at += 2;         // (a colon: nothing to do)
        i->after = encode_context_cursor(parser.at);
        i->run = to->flags & FArray ? assign_element
                 : to->type == TInt && i->value->type == TInt ? assign_integer
                                                              : assign_value;
        return i;
    }
    TokenTable table = guest_cursor(ctx().a4);
    uint16_t token = t;
    if (t == tk::Ext) {
        uint8_t number = next_cursor_byte(parser.at);
        if (int8_t(next_cursor_byte(parser.at)) >= 0 || number >= 26)
            return nullptr;
        table = guest::abi::AddressCodec::decode<const guest::Byte>(idata().AdTokens[number]);
        token = parser.next();
    }
    Node *n = parser.node(Unknown, nullptr, nullptr);
    if (!n)
        return nullptr;
    uint8_t result;
    constexpr uint8_t NoResult = 3;
    if (parser.library(*n, table, token, false, result)) {
        n->list = parser.list(n->count, false);
        n->after = encode_context_cursor(parser.at);
        i->node = n;
        i->run = call_library;
        return parser.failed || result != NoResult ? nullptr : i;
    }
    if (t == tk::Ext)
        return nullptr;
    using host::detail::require_guest;
    host::detail::IdentityDataMemory data;
    int32_t jump = int16_t(require_guest(data.load_be16(table + int16_t(t))));
    host::RoutineArg routine = host::decode_routine(require_guest(data.load_be32(table + (jump - LB_Size))));
    const host::GlueEntry *g = host::glue_entry(routine);
    i->after = encode_context_cursor(at + 2);
    if (collector_of(routine) >= 0 || !g)
        return nullptr;
    if (g->kind == host::GlueKind::nop) {       // (a colon)
        i->run = nothing;
        return i;
    }
    if (g->kind != host::GlueKind::call)
        return nullptr;
    i->routine = g->binding.call;
    i->run = call_routine;
    return i;
}

} // namespace

bool run_resolved()
{
    if (!ready())
        return false;
    uint32_t at = encode_context_cursor(pc()) - 2;
    Page *p = page_of(at);
    if (!p)
        return false;
    const void *&found = p->instructions[entry_of(at)];
    if (!found) {
        const Instruction *i = resolve(decode_context_cursor(at));
        found = i ? static_cast<const void *>(i) : &NotResolved;
    }
    if (found == &NotResolved)
        return false;
    const Instruction &i = *static_cast<const Instruction *>(found);
    i.run(i);
    return true;
}

void forget_resolved()
{
    while (used_pages) {
        Page *p = used_pages;
        used_pages = p->next;
        pages[p->number] = nullptr;
        free(p);
    }
    while (blocks) {
        Block *b = blocks;
        blocks = b->next;
        free(b);
    }
    used = BlockSize;
}

} // namespace amos::interp
#endif
