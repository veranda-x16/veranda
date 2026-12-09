#!/usr/bin/env python3
"""A new Veranda program in C, from the SDK's template (DECISIONS V723).

usage: newapp.py "<name>" [<folder>] [--class <class>] [--author <author>]
                 [--description <text>] [--icon <picture>] [--sdk <the SDK>]
                 [--no-build]

Copies the SDK's template/c into <folder> (default: the name in lower
case, spaces as "-"; it must not exist or be empty), puts the name, the
class, the author and the description into app.hdr, main.c and the
icons' comments, writes the SDK's folder into the Makefile (so a plain
"make" finds it), and builds "<name>.cvt" with make (--no-build: not).

  name         the program's name: 1-16 characters, none of / : * ? = "
  class        up to 12 characters (default: the name's letters and
               digits); the desktop knows a program and its documents by it
  author       up to 19 characters (default: git's user.name, else "You")
  description  up to 95 characters
  icon         a picture (PNG, JPEG, GIF, BMP, WebP ...: what Pillow opens)
               made into the program's three icons, icon.txt, small.txt and
               icon.pbm, in place of the template's (veranda-icon.py, beside
               this script; needs Pillow: python3 -m pip install pillow)

The SDK: --sdk, else $VSDK, else the SDK this script is in (<sdk>/tools),
else a Veranda checkout's build/sdk ("make sdk" there makes it).
MIT licence (see LICENSE).
"""
import os
import re
import shutil
import subprocess
import sys

FILES = ['main.c', 'app.hdr', 'Makefile', 'icon.txt', 'small.txt', 'icon.pbm', 'tile.txt']
BAD = set('/:*?="')


def die(msg):
    sys.exit('newapp: ' + msg)


def find_sdk(given):
    here = os.path.dirname(os.path.abspath(__file__))
    for d in (given, os.environ.get('VSDK'), os.path.join(here, '..'), os.path.join(here, '..', 'build', 'sdk')):
        if d and os.path.isfile(os.path.join(d, 'include', 'veranda.h')):
            return os.path.abspath(d)
    if given:
        die('no Veranda SDK in %s (its include/veranda.h)' % given)
    die('no Veranda SDK found: run "make sdk" in a Veranda checkout, or give --sdk <its build/sdk>')


def icons_from(picture, name, folder):
    """(V776) the three icons from a picture, by veranda-icon.py"""
    import importlib.util
    here = os.path.dirname(os.path.abspath(__file__))
    spec = importlib.util.spec_from_file_location('veranda_icon', os.path.join(here, 'veranda-icon.py'))
    vi = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(vi)
    vi.need_pil()
    try:
        ic = vi.Icons(vi.load(picture), vi.Options(), name)
    except (OSError, ValueError) as e:
        die('the icon: %s' % e)
    vi.write(ic, {k: os.path.join(folder, f) for k, f in (('icon3', 'icon.txt'), ('icon16', 'small.txt'),
                                                         ('pbm', 'icon.pbm'))})
    print('newapp: its icons from %s (icon.txt, small.txt, icon.pbm)' % picture)


def args(a):
    opt = {'class': None, 'author': None, 'description': None, 'icon': None, 'sdk': None, 'build': True}
    pos = []
    while a:
        x = a.pop(0)
        if x == '--no-build':
            opt['build'] = False
        elif x.startswith('--') and x[2:] in opt and a:
            opt[x[2:]] = a.pop(0)
        elif x.startswith('-'):
            sys.exit(__doc__)
        else:
            pos.append(x)
    if not 1 <= len(pos) <= 2:
        sys.exit(__doc__)
    return pos, opt


def main():
    pos, opt = args(sys.argv[1:])
    name = pos[0].strip()
    if not 1 <= len(name) <= 16 or BAD & set(name) or not name.isprintable():
        die('the name: 1-16 characters, none of / : * ? = "')
    try:
        name.encode('latin-1')
    except UnicodeError:
        die('the name: Latin-1 characters only')
    cls = opt['class'] or re.sub(r'[^A-Za-z0-9]', '', name)[:12] or 'MyProgram'
    if not 1 <= len(cls) <= 12 or not cls.isprintable():
        die('the class: 1-12 characters')
    author = opt['author']
    if author is None:
        try:
            author = subprocess.run(['git', 'config', 'user.name'], capture_output=True, text=True).stdout.strip()
        except OSError:
            author = ''
        author = author or 'You'
    author = author[:19]
    desc = (opt['description'] or 'A Veranda program in C.')[:95]
    folder = pos[1] if len(pos) > 1 else re.sub(r'[^a-z0-9]+', '-', name.lower()).strip('-') or 'my-program'
    if os.path.exists(folder) and (not os.path.isdir(folder) or os.listdir(folder)):
        die('%s is there already and not empty' % folder)

    if opt['icon'] and not os.path.isfile(opt['icon']):
        die('no picture %s' % opt['icon'])
    sdk = find_sdk(opt['sdk'])
    tpl = os.path.join(sdk, 'template', 'c')
    if not os.path.isfile(os.path.join(tpl, 'main.c')):
        die('the SDK %s has no template/c' % sdk)
    os.makedirs(folder, exist_ok=True)
    log = (re.sub(r'[^A-Z0-9]+', ' ', cls.upper()).strip() or 'PROGRAM') + ' RUNNING'
    for f in FILES:
        s = open(os.path.join(tpl, f), encoding='latin-1').read()
        if f == 'app.hdr':
            s = re.sub(r'(?m)^(name\s*=).*$', lambda m: m.group(1) + ' ' + name, s)
            s = re.sub(r'(?m)^(class\s*=).*$', lambda m: m.group(1) + ' ' + cls, s)
            s = re.sub(r'(?m)^(author\s*=).*$', lambda m: m.group(1) + ' ' + author, s)
            s = re.sub(r'(?m)^(description\s*=).*$', lambda m: m.group(1) + ' ' + desc, s)
        elif f == 'Makefile':
            s = s.replace('ifndef VSDK\n', '# the SDK this program was made with (newapp.py)\nVSDK ?= %s\n\nifndef VSDK\n'
                          % sdk, 1)
            s = s.replace('TEMPLATE C RUNNING', log)
        else:
            s = s.replace('Hello C', name.replace('\\', '\\\\').replace('"', '\\"') if f == 'main.c' else name)
            s = s.replace('TEMPLATE C RUNNING', log)
        open(os.path.join(folder, f), 'w', encoding='latin-1').write(s)
    print('newapp: "%s" (class %s, by %s) in %s, from %s' % (name, cls, author, folder, tpl))
    if opt['icon']:
        icons_from(opt['icon'], name, folder)
    if opt['build']:
        if not shutil.which('cl65'):
            die('cl65 (cc65) is not on the PATH: install cc65, then run "make" in %s' % folder)
        r = subprocess.run(['make', '-C', folder])
        if r.returncode:
            die('make failed in %s' % folder)
        print('newapp: built "%s/%s.cvt": copy it to the SD card and open it from the desktop' % (folder, name))
    print('next: edit %s/main.c, then "make" (build and check), "make run" (the emulator)' % folder)


if __name__ == '__main__':
    main()
