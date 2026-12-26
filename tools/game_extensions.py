#!/usr/bin/env python3
"""The extensions a game's programs use, checked and written down (make game):

  game_extensions.py FOLDER NAME --config AMOSPro_Interpreter_Config [--profile FILE] [SLOT=FILE ...]

A program says an extension's command by the extension's slot and the command's place in its table,
nothing else: in another setup the same program calls other commands. This reads the tokens of every
.AMOS program in FOLDER, finds the extension of each slot they use (SLOT=FILE here, else the
[extensions] of FOLDER/NAME.amos.conf or --profile's file, else the interpreter's configuration, else
the distribution's) and stops if there is none, if this computer's AMOS does not have it, or if it has no
such command. Then FOLDER/NAME.amos.conf, which the player reads after the user's, gives those slots
these extensions. Commands that are not implemented yet are told (they raise an error when they run).
"""
import argparse
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amostok  # noqa: E402
import ext_config  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIBS = os.path.join(ROOT, 'AMOS', 'APSystem')
LINKED = ['AMOSPro_Music.Lib', 'AMOSPro_Compact.Lib', 'AMOSPro_Request.Lib', 'AMOSPro_IOPorts.Lib']
TK_ENDPROC = 0x0390
LOCKED, COMPILED = 0x20, 0x10               # a procedure's flags


class Problem(Exception):
    pass


def commands_of(file):
    """{offset: (name, implemented)} of an extension linked into the host's AMOS, or None"""
    for f in LINKED:
        if f.lower() == file.lower():
            table = amostok.TokenTable.from_lib(os.path.join(LIBS, f))
            return {o: (amostok.name_text(e.base), True) for o, e in table.by_offset.items()}
    folder = os.path.join(ROOT, 'data', 'extensions')
    for f in sorted(os.listdir(folder)):
        with open(os.path.join(folder, f), encoding='utf-8') as h:
            manifest = json.load(h)
        if manifest['file'].lower() == file.lower():
            return {c['offset']: (c['name'], c['status'] != 'stub') for c in manifest['commands']}
    return None


def configured(path):
    """{slot: file} of an interpreter's configuration"""
    with open(path, 'rb') as f:
        texts = ext_config.messages_of(f.read())
    names = {slot: texts[ext_config.FIRST + slot - 2].decode('latin-1').split(' ')[0].replace(':', '/').split('/')[-1]
             for slot in range(1, 27)}
    return {slot: name for slot, name in names.items() if name}


def unlocked(lines):
    """The lines with those of the locked procedures decoded (as the verifier's ProCode)"""
    lines, n = list(lines), 0
    while n < len(lines):
        line = lines[n]
        n += 1
        if len(line) < 14 or struct.unpack_from('>H', line, 2)[0] != amostok.TK_PROC or not line[10] & LOCKED:
            continue
        size, step2 = struct.unpack_from('>LH', line, 4)
        key, step = ((size << 8) | (size >> 24)) & 0xFFFFFF00 | line[11], 1
        while n < len(lines):
            out = bytearray(lines[n])
            for i in range(4, len(out), 2):
                struct.pack_into('>H', out, i, struct.unpack_from('>H', out, i)[0] ^ (key & 0xFFFF))
                key = (key & 0xFFFF0000) | ((key + step) & 0xFFFF)
                step = (step + step2) & 0xFFFF
                key = ((key >> 1) | (key << 31)) & 0xFFFFFFFF
            lines[n] = bytes(out)
            n += 1
            if len(out) >= 4 and struct.unpack_from('>H', out, 2)[0] == TK_ENDPROC:
                break
    return lines


def used(program):
    """The (slot, offset) of the extensions' commands in a program; whether it has compiled procedures"""
    found, compiled = set(), False
    for line in unlocked(program.lines):
        pos = 2
        while pos + 1 < len(line):
            token = struct.unpack_from('>H', line, pos)[0]
            pos += 2
            if not token:
                break
            if token == amostok.TK_PROC and line[pos + 6] & COMPILED:
                compiled = True
            if token == amostok.TK_EXT:
                found.add((line[pos], struct.unpack_from('>H', line, pos + 2)[0]))
            pos += amostok.token_size(token, line, pos)
    return found, compiled


def check(commands, slots):
    """The extensions ({slot: file}) of the commands ({(slot, offset): program}); those not implemented"""
    pinned, missing = {}, []
    for (slot, offset), program in sorted(commands.items()):
        file = slots.get(slot)
        table = commands_of(file) if file else None
        if table is None or offset not in table:
            why = (f'{file} in slot {slot} has no command {offset}' if table is not None else
                   f'{file} (slot {slot}) is not in this AMOS' if file else f'slot {slot} has no extension')
            needed = {o for s, o in commands if s == slot}
            fits = [f for f in sorted(manifests()) + LINKED if needed <= set(commands_of(f))]
            hint = f' (the commands used are all in {", ".join(fits)}: say EXTENSIONS="{slot}=FILE")' if fits else ''
            raise Problem(f'{program}: {why}{hint}')
        pinned[slot] = file
        name, implemented = table[offset]
        if not implemented:
            missing.append(f'{program}: {name} ({file}) is not implemented yet: it raises an error')
    return pinned, missing


def manifests():
    folder = os.path.join(ROOT, 'data', 'extensions')
    for f in os.listdir(folder):
        with open(os.path.join(folder, f), encoding='utf-8') as h:
            yield json.load(h)['file']


def split_profile(text):
    """A profile's lines but its [extensions], and {slot: file} of these"""
    rest, slots, section = [], {}, ''
    for line in text.splitlines():
        s = line.strip()
        if s.startswith('['):
            section = s.strip('[]').lower()
        if section != 'extensions':
            rest.append(line)
        elif '=' in s and not s.startswith(('#', ';')):
            slot, _, file = s.partition('=')
            slots[int(slot)] = file.strip()
    return rest, slots


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('folder')
    ap.add_argument('name')
    ap.add_argument('--config', required=True)
    ap.add_argument('--profile', help='the settings of the program (when the folder has none)')
    ap.add_argument('slots', nargs='*', metavar='SLOT=FILE')
    args = ap.parse_intermixed_args(argv)

    out = os.path.join(args.folder, args.name + '.amos.conf')
    source = out if os.path.exists(out) else args.profile
    rest, slots = [], ext_config.parse(None)
    slots.update(configured(args.config))
    if source and os.path.exists(source):
        with open(source, encoding='utf-8') as f:
            rest, own = split_profile(f.read())
        slots.update(own)
    if args.slots:
        slots.update(ext_config.parse(args.slots))

    commands, notes = {}, []
    for folder, _, files in sorted(os.walk(args.folder)):
        for f in sorted(files):
            if not f.lower().endswith('.amos'):
                continue
            found, compiled = used(amostok.Program.load(os.path.join(folder, f)))
            for command in found:
                commands.setdefault(command, f)
            if compiled:
                notes.append(f'{f}: a compiled procedure (68000 code) does not run on this computer')
    try:
        pinned, missing = check(commands, slots)
    except Problem as e:
        sys.exit(f'game_extensions: {e}')
    for note in notes + missing:
        print(f'warning: {note}')
    if pinned:
        while rest and not rest[-1].strip():
            rest.pop()
        lines = rest + ([''] if rest else []) + ['[extensions]'] + [f'{s} = {f}' for s, f in pinned.items()]
        with open(out, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
        print('extensions: ' + ', '.join(f'{f} in slot {s}' for s, f in pinned.items()))
    elif source and source != out and os.path.exists(source):
        with open(source, encoding='utf-8') as i, open(out, 'w', encoding='utf-8') as o:
            o.write(i.read())


if __name__ == '__main__':
    main()
