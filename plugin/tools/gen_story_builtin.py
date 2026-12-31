#!/usr/bin/env python3
"""The story packs RE-Play ships, built into the plugin:
   gen_story_builtin.py <plugin/story> <out.c>
plugin/story holds a folder for each host game, named by its adapter's id (ReHostGame.id: pe1, ...), because the
words are its hero's. In it each folder is a pack and each .txt file right in it one of its files, read as a pack in
re_story is (host-pe1/pe_re_story_files.c); a host reads only its own (runtime/pe_re_story_builtin.h). Only text goes in: recordings and pictures can't be built in yet. The packs hold the
project's own words only, never a game's (plugin/docs/RE_STORY_PACKS.md)."""
import os
import re
import sys

MOST = 1 << 20                  # STORY_FILE_MAX in pe_re_story_files.c
NAME = re.compile(r'[A-Za-z0-9_-]+$')


def packs(root):
    out = []
    for host in sorted(os.listdir(root)) if os.path.isdir(root) else []:
        home = os.path.join(root, host)
        if not os.path.isdir(home):
            continue
        if not NAME.match(host):
            raise SystemExit(f'{home}: a host game\'s folder is named by its id, with letters, digits, _ and - only')
        for folder in sorted(os.listdir(home)):
            at = os.path.join(home, folder)
            if not os.path.isdir(at):
                continue
            if not NAME.match(folder):
                raise SystemExit(f'{at}: a built-in pack\'s folder is named with letters, digits, _ and - only')
            for name in sorted(os.listdir(at)):
                path = os.path.join(at, name)
                if not name.lower().endswith('.txt') or not os.path.isfile(path) or not NAME.match(name[:-4]):
                    continue
                with open(path, 'rb') as f:
                    data = f.read()
                if len(data) > MOST:
                    raise SystemExit(f'{path}: {len(data)} bytes, and a pack file holds at most {MOST}')
                out.append((host, folder, name, data))
    return out


def main(root, target):
    found = packs(root)
    lines = ['/* Made by plugin/tools/gen_story_builtin.py from plugin/story: change those files, not this one. */',
             '#include "pe_re_story_builtin.h"', '']
    for i, (_, _, _, data) in enumerate(found):
        lines.append(f'static const unsigned char k_file{i}[] = {{')
        for at in range(0, len(data), 24):
            lines.append('    ' + ''.join(f'0x{b:02x},' for b in data[at:at + 24]))
        lines.append('    0};')
    lines.append(f'const PeReStoryBuiltin pe_re_story_builtin_packs[] = {{')
    for i, (host, folder, name, data) in enumerate(found):
        lines.append(f'    {{"{host}", "{folder}", "{name}", k_file{i}, {len(data)}}},')
    if not found:
        lines.append('    {"", "", "", (const unsigned char *)"", 0},')
    lines.append('};')
    lines.append(f'const int pe_re_story_builtin_count = {len(found)};')
    text = '\n'.join(lines) + '\n'
    old = None
    if os.path.exists(target):
        with open(target, encoding='utf-8') as f:
            old = f.read()
    if old != text:                                 # unchanged: the plugin isn't linked again
        with open(target + '.new', 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        os.replace(target + '.new', target)


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
