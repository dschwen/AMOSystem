#!/usr/bin/env python3
"""Programs that run on their own (amos --bundle, src/host/game.cpp): made and run, with the host's AMOS.

AMOS_BIN: the executable (default build/host/amos); AMOS_TREE: its AMOS tree (default: made of the
repository's), "installed" for the one the executable finds itself."""
import os
from pathlib import Path
import plistlib
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests')]
import json  # noqa: E402
import amostok  # noqa: E402
import ext_config  # noqa: E402

AMOS = Path(os.environ.get('AMOS_BIN', ROOT / 'build/host/amos')).resolve()
TREE = os.environ.get('AMOS_TREE')
MAC, WINDOWS = sys.platform == 'darwin', os.name == 'nt'
AMCAF, TURBO = 'AMOSPro_AMCAF.Lib', 'AMOSPro_TURBO_Plus.Lib'


def commands(file):
    for f in (ROOT / 'data/extensions').glob('*.json'):
        manifest = json.loads(f.read_text(encoding='utf-8'))
        if manifest['file'] == file:
            return {c['offset']: c['status'] != 'stub' for c in manifest['commands']}
    return {}


def offset(file, implemented=True, but=()):
    return next(o for o, done in sorted(commands(file).items()) if done == implemented and o not in but)


def line(*words):
    body = b''.join(struct.pack('>H', w) for w in words) + b'\0\0'
    return bytes([(len(body) + 2) // 2, 1]) + body


def command(slot, at):
    return line(amostok.TK_EXT, slot << 8 | 0xFF, at)


# Reads a file of its data, writes one, with its command line
LISTING = '''Open In 1,"data.txt"
Line Input #1,A$
Close 1
Open Out 1,"saved/result.txt"
Print #1,A$;"|";Command Line$
Close 1
'''


@unittest.skipUnless(AMOS.is_file(), f'no {AMOS}')
class Game(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.shared = tempfile.TemporaryDirectory()
        if TREE:
            cls.tree = None if TREE == 'installed' else Path(TREE)
            return
        cls.tree = Path(cls.shared.name) / 'AMOS'
        shutil.copytree(ROOT / 'AMOS/APSystem', cls.tree / 'APSystem')
        shutil.copy(ROOT / 'AMOS/AMOSPro_Interpreter_Config', cls.tree)
        ext_config.patch_file(cls.tree / 'AMOSPro_Interpreter_Config')

    @classmethod
    def tearDownClass(cls):
        cls.shared.cleanup()

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory(prefix='amos game ')         # (a space in every path)
        self.top = Path(self.dir.name).resolve()
        self.project, self.out = self.top / 'project', self.top / 'out'
        (self.project / 'saved').mkdir(parents=True)

    def tearDown(self):
        for path in self.top.rglob('*'):
            if path.is_dir() and not path.is_symlink():
                path.chmod(0o755)
        self.dir.cleanup()

    def environment(self, **more):
        env = {k: v for k, v in os.environ.items() if not k.startswith('AMOS_') and k != 'XDG_DATA_HOME'}
        env.update(AMOS_DISPLAY='none', HOME=str(self.top / 'home'), **more)
        return env

    def program(self, *lines, name='My Game.AMOS'):
        amostok.Program(lines=list(lines)).save(str(self.project / name))

    def listing(self, name='My Game.AMOS'):
        tables = amostok.Tables([str(ROOT / 'AMOS/APSystem'), str(ROOT / 'build')])
        amostok.tokenize_program(LISTING, tables).save(str(self.project / name))
        (self.project / 'data.txt').write_bytes(b'hello\r\n')

    def make(self, *args, name='My Game.AMOS', data=True, good=True):
        # (a configuration of its own: not the user's extensions)
        config = {'AMOS_CONFIG': str(self.top / 'none.conf'), 'AMOS_DEVICES': str(self.top / 'devices')}
        if self.tree:
            config['AMOS_HOME'] = str(self.tree)
        r = subprocess.run([str(AMOS), '--bundle', 'project/' + name, *(['--data', 'project'] if data else []),
                            '--out', 'out', *args], cwd=self.top, env=self.environment(**config), capture_output=True, text=True,
                           timeout=120)
        self.assertEqual(r.returncode, 0 if good else 1, r.stdout + r.stderr)
        return r.stdout + r.stderr

    def game(self, name='My Game'):
        """The folder made, its executable, its amos-game"""
        if MAC:
            app = self.out / (name + '.app')
            return app, app / 'Contents/MacOS' / name, app / 'Contents/Resources/amos-game'
        folder = self.out / name
        return folder, folder / (name + '.exe' if WINDOWS else name), folder / 'amos-game'

    def play(self, *args, **env):
        r = subprocess.run([str(self.game()[1]), *args], cwd=self.top, env=self.environment(**env), capture_output=True,
                           text=True, timeout=120)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def settings(self):
        conf = self.game()[2] / 'files/My Game.amos.conf'
        return conf.read_text() if conf.exists() else ''

    # ---- made and run

    def test_runs(self):
        self.listing()
        (self.project / '.hidden').write_text('x')
        self.make()
        folder, exe, inside = self.game()
        self.assertFalse((inside / 'files/.hidden').exists())
        self.assertFalse(list(inside.rglob('*.Lib')) + list(inside.rglob('*.library')))
        if MAC:
            info = plistlib.loads((folder / 'Contents/Info.plist').read_bytes())
            self.assertEqual(info['CFBundleExecutable'], 'My Game')
            if TREE == 'installed':
                self.assertTrue((folder / 'Contents/Frameworks/SDL2.framework/SDL2').exists())
            subprocess.run(['/usr/bin/codesign', '--verify', '--deep', '--strict', str(folder)], check=True)
        # (wherever it is put)
        moved = self.top / 'elsewhere'
        shutil.move(self.out, moved)
        self.out = moved
        self.play('one', 'two')
        results = [p for p in self.top.rglob('result.txt')]
        self.assertEqual([p.read_bytes().strip() for p in results], [b'hello|one two'])
        # (an application is not written to)
        self.assertEqual(results[0].is_relative_to(self.out), not MAC)

    @unittest.skipIf(WINDOWS or (hasattr(os, 'geteuid') and os.geteuid() == 0), 'write protection')
    def test_write_protected_and_new_version(self):
        self.listing()
        (self.project / 'saved/result.txt').write_bytes(b'shipped\n')
        self.make()

        def protect(on):
            folder = self.game()[0]
            for path in [folder, *folder.rglob('*')]:
                if not path.is_symlink():
                    mode = path.stat().st_mode
                    path.chmod(mode & ~0o222 if on else mode | stat.S_IWUSR)
        protect(True)
        self.play('first')
        saved = [p for p in (self.top / 'home').rglob('result.txt')]
        self.assertEqual([p.read_bytes().strip() for p in saved], [b'hello|first'])
        files = saved[0].parent.parent
        # a new version: what the game wrote stays, the other files are the new ones
        protect(False)
        (self.project / 'data.txt').write_bytes(b'a new one\r\n')
        (self.project / 'saved/result.txt').write_bytes(b'shipped too\n')
        (self.project / 'empty').mkdir()
        (self.project / 'more.txt').write_text('more')
        self.make()
        protect(True)
        self.play('second')
        self.assertEqual((files / 'data.txt').read_bytes(), b'a new one\r\n')
        self.assertEqual((files / 'more.txt').read_text(), 'more')
        self.assertTrue((files / 'empty').is_dir())
        self.assertEqual(saved[0].read_bytes().strip(), b'a new one|second')

    def test_made_in_its_data(self):
        self.listing()
        self.make('--out', 'project')
        self.make('--out', 'project')
        self.out = self.project
        self.assertFalse(list((self.game()[2] / 'files').rglob('game.conf')))

    def test_leaves_other_folders_alone(self):
        self.listing()
        folder = self.game()[0]
        folder.mkdir(parents=True)
        (folder / 'mine.txt').write_text('mine')
        self.assertIn('left alone', self.make(good=False))
        self.assertEqual([p.name for p in self.out.iterdir()], [folder.name])
        self.assertEqual((folder / 'mine.txt').read_text(), 'mine')

    def test_refuses(self):
        self.listing()
        for name in ('../x', 'a/b', 'a:b', '.x', 'con', 'NUL.txt', 'x.', 'amos-game'):
            self.assertIn("cannot be a game's name", self.make('--name', name, good=False))
        (self.project / 'text.AMOS').write_text('not a program at all, only a text')
        self.assertIn('is not an AMOS program', self.make(name='text.AMOS', good=False))

    @unittest.skipUnless(not MAC and not WINDOWS and shutil.which('Xvfb') and TREE != 'installed', 'a virtual display')
    def test_from_the_editor(self):
        """The Project menu's Make Standalone, with the program's folder"""
        import time
        import run
        self.listing()
        tree = self.top / 'tree/AMOS'                       # (the editor writes in its tree)
        shutil.copytree(self.tree or TREE, tree)
        xvfb, display = run.start_xvfb()
        amos = None
        try:
            env = self.environment(AMOS_HOME=str(tree), AMOS_CONFIG=str(self.top / 'none.conf'), DISPLAY=display,
                                   AMOS_DEVICES=str(self.top / 'devices'), AMOS_SCALE='1', SDL_AUDIODRIVER='dummy')
            del env['AMOS_DISPLAY']
            d = run.xinput.Display(display)
            d.move(640, 512)
            amos = subprocess.Popen([str(AMOS), '--open-document', str(self.project / 'My Game.AMOS')], env=env,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

            def glide(x, y):
                for _ in range(20):
                    d.move_by(x // 20, y // 20)
                    time.sleep(0.02)
                time.sleep(0.4)
            time.sleep(5)
            d.key('Escape')                                 # (the first screen's box)
            time.sleep(1.5)
            glide(-3000, -3000)
            d.button(3, True)
            time.sleep(0.5)
            glide(100, 0)
            glide(0, 360)
            d.button(3, False)
            time.sleep(1)
            d.key('a')
            time.sleep(0.3)
            d.key('m')
            self.out = self.project
            conf = self.game()[2] / 'game.conf'
            for _ in range(100):
                if conf.exists():
                    break
                time.sleep(0.1)
            d.close()
        finally:
            if amos:
                amos.terminate()
                amos.wait()
            run.stop(xvfb)
        self.assertTrue(conf.exists())
        self.play('from the editor')
        self.assertEqual((conf.parent / 'files/saved/result.txt').read_bytes().strip(), b'hello|from the editor')

    # ---- the extensions of its programs

    def test_no_extensions(self):
        self.program(line(amostok.TK_ENT, 0, 1))
        self.make(data=False)
        self.assertEqual(self.settings(), '')

    def test_default_slots(self):
        self.program(command(8, offset(AMCAF)), command(12, offset(TURBO)))
        self.make()
        self.assertEqual(self.settings(), f'[extensions]\n8 = {AMCAF}\n12 = {TURBO}\n')

    def test_other_slot_and_settings_kept(self):
        self.program(command(20, offset(TURBO)))
        self.assertIn(TURBO, self.make(good=False))             # (it says which one has the commands)
        (self.project / 'My Game.amos.conf').write_text(f'[extensions]\n20 = {TURBO}\n\n[window]\nfullscreen = yes\n')
        self.make()
        self.assertEqual(self.settings(), f'[window]\nfullscreen = yes\n\n[extensions]\n20 = {TURBO}\n')

    def test_wrong_extension(self):
        self.program(command(8, offset(AMCAF, but=commands(TURBO))))
        self.assertIn('has no command', self.make('--extension', f'8={TURBO}', good=False))
        self.assertIn('is not in this AMOS', self.make('--extension', '8=Other.Lib', good=False))
        self.assertEqual(list(self.out.iterdir()), [])          # (nothing half made is left)

    def test_programs_of_the_data(self):
        self.program(line(amostok.TK_ENT, 0, 1))
        self.program(command(12, offset(TURBO)), name='part2.amos')
        self.make()
        self.assertIn(f'12 = {TURBO}', self.settings())

    def test_not_implemented(self):
        self.program(command(8, offset(AMCAF, implemented=False)))
        self.assertIn('not implemented yet', self.make())

    def test_locked_procedure(self):
        proc = line(amostok.TK_PROC, 0, 0, 0, 0, amostok.TK_VAR, 0, 0x0680)[:-2] + b'zlock1\0\0'
        proc = bytes([len(proc) // 2]) + proc[1:]
        program = amostok.Program(lines=[proc, command(8, offset(AMCAF)), line(amostok.TK_ENDPROC), command(12, offset(TURBO))])
        plain = list(program.lines)
        amostok.lock_procedures(program)
        self.assertNotEqual(program.lines, plain)
        program.save(str(self.project / 'My Game.AMOS'))
        self.make()
        self.assertEqual(self.settings(), f'[extensions]\n8 = {AMCAF}\n12 = {TURBO}\n')


if __name__ == '__main__':
    unittest.main()
