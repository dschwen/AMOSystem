#!/usr/bin/env python3
"""The extensions of a game (tools/game_extensions.py): the slots its programs' tokens use, checked and
written into its settings."""
import contextlib
import io
import os
import struct
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
sys.path.insert(0, os.path.join(ROOT, 'tests'))
import amostok  # noqa: E402
import game_extensions as game  # noqa: E402
import run  # noqa: E402

CONFIG = os.path.join(ROOT, 'AMOS', 'AMOSPro_Interpreter_Config')
AMCAF, TURBO = 'AMOSPro_AMCAF.Lib', 'AMOSPro_TURBO_Plus.Lib'


def offset(file, implemented=True, but=()):
    return next(o for o, (_, done) in sorted(game.commands_of(file).items()) if done == implemented and o not in but)


def line(*words):
    body = b''.join(struct.pack('>H', w) for w in words) + b'\0\0'
    return bytes([(len(body) + 2) // 2, 1]) + body


def command(slot, at):
    return line(amostok.TK_EXT, slot << 8 | 0xFF, at)


class GameExtensions(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.folder = self.dir.name
        self.conf = os.path.join(self.folder, 'game.amos.conf')

    def tearDown(self):
        self.dir.cleanup()

    def make(self, *lines, name='game.AMOS'):
        amostok.Program(lines=list(lines)).save(os.path.join(self.folder, name))

    def check(self, *slots):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            game.main([self.folder, 'game', '--config', CONFIG, *slots])
        return out.getvalue()

    def settings(self):
        with open(self.conf, encoding='utf-8') as f:
            return f.read()

    def fails(self, text, *slots):
        with self.assertRaises(SystemExit) as e:
            self.check(*slots)
        self.assertIn(text, str(e.exception))

    def test_none(self):
        self.make(line(amostok.TK_ENT, 0, 1))
        self.check()
        self.assertFalse(os.path.exists(self.conf))

    def test_default_slots(self):
        self.make(command(1, offset('AMOSPro_Music.Lib')), command(8, offset(AMCAF)))
        self.check()
        self.assertEqual(self.settings(), f'[extensions]\n1 = AMOSPro_Music.Lib\n8 = {AMCAF}\n')

    def test_other_slot_and_settings_kept(self):
        self.make(command(20, offset(TURBO)))
        self.fails(TURBO)                               # (it says which one has the commands)
        with open(self.conf, 'w', encoding='utf-8') as f:
            f.write(f'[extensions]\n20 = {TURBO}\n\n[window]\nfullscreen = yes\n')
        self.check()
        self.assertEqual(self.settings(), f'[window]\nfullscreen = yes\n\n[extensions]\n20 = {TURBO}\n')

    def test_wrong_extension(self):
        bad = next(o for o in sorted(game.commands_of(AMCAF)) if o not in game.commands_of(TURBO))
        self.make(command(8, bad))
        self.fails('has no command', f'8={TURBO}')
        self.fails('is not in this AMOS', '8=Other.Lib')

    def test_programs_of_the_data(self):
        self.make(line(amostok.TK_ENT, 0, 1))
        self.make(command(12, offset(TURBO)), name='part2.amos')
        self.check()
        self.assertIn(f'12 = {TURBO}', self.settings())

    def test_not_implemented(self):
        self.make(command(8, offset(AMCAF, implemented=False)))
        self.assertIn('not implemented yet', self.check())

    def test_locked_procedure(self):
        at = offset(AMCAF)
        proc = line(amostok.TK_PROC, 0, 0, 0, 0, amostok.TK_VAR, 0, 0x0680)[:-2] + b'zlock1\0\0'
        proc = bytes([len(proc) // 2]) + proc[1:]
        program = amostok.Program(lines=[proc, command(8, at), line(game.TK_ENDPROC), command(12, offset(TURBO))])
        plain = list(program.lines)
        run.lock_procedures(program)
        self.assertNotEqual(program.lines, plain)
        self.assertEqual(game.unlocked(program.lines)[1:], plain[1:])
        self.assertEqual(game.used(program)[0], {(8, at), (12, offset(TURBO))})


if __name__ == '__main__':
    unittest.main()
