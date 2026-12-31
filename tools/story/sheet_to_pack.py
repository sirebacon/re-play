#!/usr/bin/env python3
"""Turns writers' dialogue sheets (.xlsx) into a story pack.

  python3 sheet_to_pack.py "Leon A.xlsx" "Claire B.xlsx" --name "Our script" --author "Us" --out <folder of packs>
  python3 sheet_to_pack.py "RE2 Leon.xlsx" "RE2 Claire.xlsx" --name "RE-Play" --host pe1 --out plugin/story/pe1

--host names the host game whose hero says the new words (its adapter's id, such as pe1): another host game leaves
the pack out. The packs built into RE-Play go in plugin/story/<host>.

Each writer can send back their own copy: only cells somebody filled in are used. The pack is a new folder in --out
(the game's re_story folder, or anywhere). Python 3.8 or later, nothing else to install.

What a sheet needs: a row of headings with "Pack name", whose cells hold a change as packs name it.
  [voice leon/1/3]   "New line in A", "New line in B"; optional "Who speaks", "Scenario", "Seconds"
  [text 1-01/13]     "New: Leon A", "New: Claire B" and so on; optional "Leon sees it in", "Claire sees it in"
A spoken line's old voice is silenced. A recording takes its place when a WAV file called leon_1_3_a.wav (that scenario)
or leon_1_3.wav (both) is in the pack's folder. The pack's format: plugin/docs/RE_STORY_PACKS.md."""
import argparse
import os
import re
import sys
import zipfile
import xml.etree.ElementTree as ET

MOST = 199                      # letters in a message or subtitle (PeReSession.said)
FAST = 20                       # letters a second: more than most people read
MARK = '; Made from a sheet by sheet_to_pack.py. Changes here are lost when it is made again.'
PLAIN = {'\u2018': "'", '\u2019': "'", '\u201c': '"', '\u201d': '"', '\u2013': '-', '\u2014': '-', '\u2026': '...', '\u00a0': ' '}
VOICE = re.compile(r'\[voice ([a-z0-9_]+)/(\d+)/(\d+)\]$')
TEXT = re.compile(r'\[text ([0-9A-F]+-[0-9A-F]+/\d+)\]$', re.I)
NEW_TEXT = re.compile(r'new: (.+) ([ab])$')
NEW_VOICE = re.compile(r'new line in ([ab])$')
MAIN = '{http://schemas.openxmlformats.org/spreadsheetml/2006/main}'
REL = '{http://schemas.openxmlformats.org/officeDocument/2006/relationships}'


def _words(node):
    """A string cell's text; not the reading help (rPh) East Asian sheets keep beside it."""
    return ''.join(t.text or '' for part in node for t in ([part] if part.tag == MAIN + 't' else part.findall(MAIN + 't'))
                   if part.tag in (MAIN + 't', MAIN + 'r'))


def read_xlsx(path):
    """[(sheet name, [(row number, {column letters: text})])]"""
    with zipfile.ZipFile(path) as z:
        names = set(z.namelist())
        shared = []
        if 'xl/sharedStrings.xml' in names:
            shared = [_words(si) for si in ET.fromstring(z.read('xl/sharedStrings.xml')).findall(MAIN + 'si')]
        target = {r.get('Id'): r.get('Target') for r in ET.fromstring(z.read('xl/_rels/workbook.xml.rels'))}
        out = []
        for sheet in ET.fromstring(z.read('xl/workbook.xml')).iter(MAIN + 'sheet'):
            where = target.get(sheet.get(REL + 'id'), '')
            where = where.lstrip('/') if where.startswith('/') else 'xl/' + where
            if where not in names:
                continue
            rows = []
            for n, row in enumerate(ET.fromstring(z.read(where)).iter(MAIN + 'row'), 1):
                cells = {}
                for k, c in enumerate(row.findall(MAIN + 'c')):
                    v, kind = c.find(MAIN + 'v'), c.get('t')
                    if kind == 'inlineStr':
                        text = _words(c.find(MAIN + 'is')) if c.find(MAIN + 'is') is not None else ''
                    elif v is None or v.text is None:
                        text = ''
                    else:
                        text = shared[int(v.text)] if kind == 's' else v.text
                    ref = re.match('[A-Z]+', c.get('r') or '')
                    cells[ref.group() if ref else k] = text
                rows.append((int(row.get('r') or n), cells))
            out.append((sheet.get('name'), rows))
        return out


def tables(path):
    """The sheets with a "Pack name" heading: (where, row number, {heading in lower case: text}) for each row under it."""
    for name, rows in read_xlsx(path):
        head = None
        for n, cells in rows:
            if head is None:
                found = {k: v.strip().lower() for k, v in cells.items() if v.strip()}
                if 'pack name' in found.values():
                    head = found
                continue
            yield f'{os.path.basename(path)}, {name}, row {n}', {head[k]: v.strip() for k, v in cells.items() if k in head}


def plain(text):
    text = ''.join(PLAIN.get(c, c) for c in text)
    return ' '.join(text.split())


class Pack:
    def __init__(self, folder=None):
        self.lines = {}         # (kind, key, player, scenario) -> (words, where)
        self.problems = []
        self.folder = folder

    def problem(self, where, what):
        self.problems.append(f'{where}: {what}')

    def put(self, where, kind, key, player, scenario, words):
        had = self.lines.get((kind, key, player, scenario))
        if had and had[0] != words:
            self.problem(where, f'different words for the same line as in {had[1]}. The first ones are used')
        elif not had:
            self.lines[kind, key, player, scenario] = (words, where)

    def fits(self, where, words, letters_only):
        if len(words.encode('utf-8')) > MOST:
            self.problem(where, f'{len(words)} letters long, and the most is {MOST}. Left out')
        elif letters_only and any(not ' ' <= c <= '~' for c in words):
            odd = ''.join(sorted({c for c in words if not ' ' <= c <= '~'}))
            self.problem(where, f'a message can\'t show {odd}. Left out')
        else:
            return True
        return False

    def add(self, path):
        rows = 0
        for where, row in tables(path):
            name = row.get('pack name', '')
            if not name:
                continue
            rows += 1
            voice, text = VOICE.match(name), TEXT.match(name)
            if voice:
                self._voice(where, voice, row)
            elif text:
                self._text(where, text.group(1).upper(), row)
            else:
                self.problem(where, f'"{name}" isn\'t a name this tool knows. It should be left as it was')
        if not rows:
            self.problem(os.path.basename(path), 'no "Pack name" column, so this isn\'t one of the writers\' sheets')

    def _voice(self, where, name, row):
        only = row.get('scenario', '').lower()
        for heading, cell in row.items():
            new = NEW_VOICE.match(heading)
            words = plain(cell)
            if not new or not words:
                continue
            s = new.group(1)
            at = f'{where}, "{heading}"'
            if only.endswith(' only') and only != s + ' only':
                self.problem(at, f'this line is never heard in {s.upper()} (the grey cells). Left out')
                continue
            who = plain(row.get('who speaks', ''))
            if who and not words.lower().startswith(who.lower() + ':'):
                words = f'{who}: {words}'
            if not self.fits(at, words, False):
                continue
            try:
                seconds = float(row.get('seconds', '') or 0)
            except ValueError:
                seconds = 0
            if seconds and len(words) > FAST * max(seconds, 2):
                self.problem(at, f'{len(words)} letters for {seconds:g} seconds is a lot to read. Used, but try a shorter one')
            self.put(at, 'voice', '/'.join(name.groups()[1:]), name.group(1), s, words)

    def _text(self, where, key, row):
        for heading, cell in row.items():
            new = NEW_TEXT.match(heading)
            words = plain(cell)
            if not new or not words:
                continue
            player, s = new.groups()
            at = f'{where}, "{heading}"'
            seen = row.get(f'{player} sees it in', '').lower()
            if seen == 'never' or (seen.endswith(' only') and seen != s + ' only'):
                self.problem(at, f'{player.capitalize()} never sees this in {s.upper()} (the grey cells). Left out')
            elif self.fits(at, words, True):
                self.put(at, 'text', key, player, s, words)

    def _play(self, player, key, scenario):
        for name in ([f'{player}_{key}_{scenario}'] if scenario else []) + [f'{player}_{key}']:
            name = name.replace('/', '_') + '.wav'
            if self.folder and os.path.isfile(os.path.join(self.folder, name)):
                return name
        return 'off'

    def write(self, name, author, host=''):
        out = [MARK, 'format = 1', 'game = re2', *([f'host = {host}'] if host else []), f'name = {plain(name)}']
        if author:
            out.append(f'author = {plain(author)}')
        def order(k):
            return [k[0], *[int(x, 16) for x in re.split('[-/]', k[1])], k[2], k[3]]
        done = set()
        for k in sorted(self.lines, key=order):
            if k in done:
                continue
            kind, key, player, scenario = k
            words = self.lines[k][0]
            # the same words in A and B: one change for both, so a run that is neither has them too
            other = (kind, key, player, 'b' if scenario == 'a' else 'a')
            if other in self.lines and self.lines[other][0] == words and (
                    kind == 'text' or self._play(player, key, 'a') == self._play(player, key, 'b')):
                done.add(other)
                scenario = None
            out += ['', f'[voice {player}/{key}]' if kind == 'voice' else f'[text {key}]']
            if kind == 'text':
                out.append(f'player = {player}')
            if scenario:
                out.append(f'scenario = {scenario}')
            if kind == 'voice':
                out += [f'play = {self._play(player, key, scenario or "a")}', f'subtitle = {words}']
            else:
                out.append(f'say = {words}')
        return '\n'.join(out) + '\n'


def folder_name(name):
    return re.sub('[^a-z0-9]+', '_', name.lower()).strip('_') or 'pack'


def host_id(text):
    if text and not re.fullmatch(r'[a-z0-9_-]+', text):
        raise argparse.ArgumentTypeError(f'{text!r} isn\'t a host game\'s id, such as pe1')
    return text


def main(argv=None):
    p = argparse.ArgumentParser(description="Turns writers' dialogue sheets into a story pack.")
    p.add_argument('sheets', nargs='+', help='.xlsx files; one for each writer, or one for all')
    p.add_argument('--name', default='New dialogue', help='what the game calls the pack')
    p.add_argument('--author', default='')
    p.add_argument('--host', default='', type=host_id,
                   help='the host game whose hero says the words, by its id (pe1): other host games leave the pack out')
    p.add_argument('--out', default='.', help='the folder the pack goes in, such as the game\'s re_story folder')
    a = p.parse_args(argv)
    folder = os.path.join(a.out, folder_name(a.name))
    path = os.path.join(folder, 'pack.txt')
    if os.path.exists(path):
        with open(path, encoding='utf-8', errors='replace') as f:
            if f.readline().rstrip('\r\n') != MARK:
                print(f'{path} wasn\'t made by this tool, so it is left alone. Choose another --name.')
                return 1
    pack = Pack(folder)
    for sheet in a.sheets:
        try:
            pack.add(sheet)
        except (OSError, zipfile.BadZipFile, KeyError, IndexError, ValueError, ET.ParseError) as e:
            print(f'{sheet} can\'t be read as an .xlsx file ({e}). Nothing was written.')
            return 1
    for what in pack.problems:
        print(what)
    if not pack.lines:
        print('No new lines were found, so no pack was written.')
        return 1
    text = pack.write(a.name, a.author, a.host)
    os.makedirs(folder, exist_ok=True)
    with open(path + '.new', 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    os.replace(path + '.new', path)
    print(f'{len(pack.lines)} new lines, {len(pack.problems)} to look at. Written to {path}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
