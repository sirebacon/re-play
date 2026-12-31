#!/usr/bin/env python3
"""Turns writers' dialogue sheets (.xlsx) into a story pack.

  python3 sheet_to_pack.py "Leon A.xlsx" "Claire B.xlsx" --name "Our script" --author "Us" --out <folder of packs>
  python3 sheet_to_pack.py "RE2 Leon.xlsx" "RE2 Claire.xlsx" --name "RE-Play" --host pe1 --out plugin/story/pe1

--host names the host game whose hero says the new words (its adapter's id, such as pe1): another host game leaves
the pack out. The packs built into RE-Play go in plugin/story/<host>.

Each writer can send back their own copy: only cells somebody filled in are used. The pack is a new folder in --out
(the game's re_story folder, or anywhere). Python 3.8 or later, nothing else to install.

What a sheet needs: a row of headings with "Pack name", whose cells hold a change as packs name it.
  [voice leon/1/3]   "New line in A", "New line in B"; optional "Who speaks", "Scenario", "Seconds", "Time" (how long
                     the scene waits: seconds, or "read"; empty: as long as the old voice), "Checked by ear"
  [text 1-01/13]     "New: Leon A", "New: Claire B" and so on; optional "Leon sees it in", "Claire sees it in"
  [note chris_diary] "New title", "New pages" (a line of --- between pages, a new line in the cell for each line)
A spoken line's old voice is silenced. A recording takes its place when a WAV file called leon_1_3_a.wav (that scenario)
or leon_1_3.wav (both) is in the pack's folder. The pack's format: plugin/docs/RE_STORY_PACKS.md.

  --split   a file for each part of the game (AREAS) in place of one pack.txt, for a long script
  --check   writes nothing: how much is written, and what still needs a look

Another column is read in _voice or _text and put in the line's settings; the rest passes it along."""
import argparse
import os
import re
import sys
import zipfile
import xml.etree.ElementTree as ET

TITLE = 47                      # letters in a note's name (STORY_NAME in pe_re_story.c)
PAGE_LINES, PAGE_WORDS, PAGES = 12, 600, 64   # a note's page and pages (STORY_PAGE_LINES, PE_RE_DOC_WORDS)
MOST = 199                      # letters in a message or subtitle (PeReSession.said)
FAST = 20                       # letters a second: more than most people read
LONGEST = 120                   # seconds a line can take (STORY_TIME_MAX in pe_re_story.c)
# --split: the stage a room or voice is in (the first part of 1-0E or leon/1/3) and its file
AREAS = {'0': 'shared', '1': 'streets_and_station', '2': 'station', '3': 'basement', '4': 'sewers', '5': 'factory', '6': 'lab', '7': 'escape'}
MARK = '; Made from a sheet by sheet_to_pack.py. Changes here are lost when it is made again.'
PLAIN = {'\u2018': "'", '\u2019': "'", '\u201c': '"', '\u201d': '"', '\u2013': '-', '\u2014': '-', '\u2026': '...', '\u00a0': ' '}
VOICE = re.compile(r'\[voice ([a-z0-9_]+)/(\d+)/(\d+)\]$')
TEXT = re.compile(r'\[text ([0-9A-F]+-[0-9A-F]+/\d+)\]$', re.I)
NOTE = re.compile(r'\[note ([a-z0-9_]+)\]$')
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
                if 'note' in found.values() and {'new title', 'new pages'} & set(found.values()):
                    found = {k: 'pack name' if v == 'note' else v for k, v in found.items()}   # a workbook made before
                if 'pack name' in found.values():
                    head = found
                continue
            yield f'{os.path.basename(path)}, {name}, row {n}', {head[k]: v.strip() for k, v in cells.items() if k in head}


def part_of(key):
    """The file, without .txt, a line goes in: "1_streets_and_station" for 1-0E/13 and 1/3."""
    stage = re.split('[-/]', key)[0].lower()
    return f'{stage}_{AREAS[stage]}' if stage in AREAS else f'{stage}_more'


def plain(text):
    text = ''.join(PLAIN.get(c, c) for c in text)
    return ' '.join(text.split())


class Pack:
    def __init__(self, folder=None):
        self.lines = {}         # (kind, key, player, scenario) -> ({setting: value}, where)
        self.slots = set()      # every such place a line can go
        self.heard = set()      # (key, player) of spoken lines marked as checked by ear
        self.asks_heard = False # a sheet has that column
        self.problems = []
        self.folder = folder

    def problem(self, where, what):
        self.problems.append(f'{where}: {what}')

    def put(self, where, kind, key, player, scenario, line):
        """`line`: the settings a writer chose, in the order the pack has them."""
        had = self.lines.get((kind, key, player, scenario))
        if had and had[0] != line:
            what = 'words' if list(had[0].values())[0] != list(line.values())[0] else 'settings'
            self.problem(where, f'different {what} for the same line as in {had[1]}. The first ones are used')
        elif not had:
            self.lines[kind, key, player, scenario] = (line, where)

    def time(self, where, cell):
        """A Time cell as packs write it: "read", "4.5", or None for the old voice's own."""
        cell = cell.strip().lower()
        if not cell or cell == 'read':
            return cell or None
        try:
            seconds = round(float(cell.replace(',', '.')), 2)
        except ValueError:
            seconds = 0
        if 0 < seconds <= LONGEST:
            return f'{seconds:.2f}'.rstrip('0').rstrip('.')
        self.problem(where, f'"{cell}" isn\'t a time. Use "read", or seconds up to {LONGEST}. The old voice\'s own time is kept')
        return None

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
            voice, text, note = VOICE.match(name), TEXT.match(name), NOTE.match(name)
            if voice:
                self._voice(where, voice, row)
            elif note:
                self._note(where, note.group(1), row)
            elif text:
                self._text(where, text.group(1).upper(), row)
            else:
                self.problem(where, f'"{name}" isn\'t a name this tool knows. It should be left as it was')
        if not rows:
            self.problem(os.path.basename(path), 'no "Pack name" column, so this isn\'t one of the writers\' sheets')

    def _voice(self, where, name, row):
        only = row.get('scenario', '').lower()
        player, key = name.group(1), '/'.join(name.groups()[1:])
        self.asks_heard |= 'checked by ear' in row
        if row.get('checked by ear', '').lower() in ('yes', 'y', 'x', 'true', '1'):
            self.heard.add((key, player))
        if not only.endswith(' only') or only[0] in 'ab':
            self.slots |= {('voice', key, player, s) for s in ('ab' if not only.endswith(' only') else only[0])}
        time, asked = None, False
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
            if not asked:
                time, asked = self.time(f'{where}, "time"', row.get('time', '')), True
            try:
                seconds = float(row.get('seconds', '') or 0)
            except ValueError:
                seconds = 0
            # the game keeps words up for a moment after a short voice, but not after a time the writer chose
            seconds = 0 if time == 'read' else float(time) if time else max(seconds, 2) if seconds else 0
            if seconds and len(words) > FAST * seconds:
                self.problem(at, f'{len(words)} letters for {seconds:g} seconds is a lot to read. Used, but try a shorter one, or "read" as its Time')
            self.put(at, 'voice', key, player, s, {'subtitle': words, **({'time': time} if time else {})})
        if row.get('time', '') and not any(NEW_VOICE.match(h) and plain(c) for h, c in row.items()):
            self.problem(f'{where}, "time"', 'there is no new line in this row, so its time isn\'t used')

    def _text(self, where, key, row):
        for player in [h[:-len(' sees it in')] for h in row if h.endswith(' sees it in')]:
            seen = row[f'{player} sees it in'].lower()
            if seen != 'never':
                self.slots |= {('text', key, player, s) for s in 'ab' if not seen.endswith(' only') or seen == s + ' only'}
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
                self.put(at, 'text', key, player, s, {'say': words})

    def _note(self, where, name, row):
        self.slots.add(('note', name, '', ''))
        line = {}
        title = plain(row.get('new title', ''))
        if title:
            at = f'{where}, "new title"'
            if len(title) > TITLE:
                self.problem(at, f'{len(title)} letters long, and the most is {TITLE}. Left out')
            elif any(not ' ' <= c <= '~' for c in title):
                self.problem(at, f'a title can\'t show {"".join(sorted({c for c in title if not " " <= c <= "~"}))}. Left out')
            else:
                line['title'] = title
        cell = row.get('new pages', '').replace('\r\n', '\n').replace('\r', '\n')
        pages, page = [], []
        for text in cell.split('\n') + ['---']:
            if text.strip() == '---':
                while page and not page[-1]:
                    page.pop()
                if page:
                    pages.append(page)
                page = []
            elif page or text.strip():
                page.append(plain(text))
        at = f'{where}, "new pages"'
        for n, page in enumerate(pages, 1):
            odd = {c for c in ''.join(page) if not ' ' <= c <= '~'}
            if len(page) > PAGE_LINES:
                self.problem(at, f'page {n} has {len(page)} lines, and a page holds {PAGE_LINES}. The note\'s pages are left out')
            elif len('\n'.join(page)) > PAGE_WORDS:
                self.problem(at, f'page {n} has {len(chr(10).join(page))} letters, and a page holds {PAGE_WORDS}. The note\'s pages are left out')
            elif odd:
                self.problem(at, f'page {n} can\'t show {"".join(sorted(odd))}. The note\'s pages are left out')
            else:
                continue
            break
        else:
            if len(pages) > PAGES:
                self.problem(at, f'{len(pages)} pages, and a note has at most {PAGES}. Left out')
            elif pages:
                line['pages'] = pages
        if line:
            self.put(where, 'note', name, '', '', line)

    def _play(self, player, key, scenario):
        for name in ([f'{player}_{key}_{scenario}'] if scenario else []) + [f'{player}_{key}']:
            name = name.replace('/', '_') + '.wav'
            if self.folder and os.path.isfile(os.path.join(self.folder, name)):
                return name
        return 'off'

    def files(self, name, author, split=False, host=''):
        """{file name: text}. Split, pack.txt says whose the pack is and the lines are in a file for each part."""
        top = [MARK, 'format = 1', 'game = re2', *([f'host = {host}'] if host else [])]
        about = [f'name = {plain(name)}'] + ([f'author = {plain(author)}'] if author else [])
        if not split:
            return {'pack.txt': '\n'.join(top + about + self._lines(self.lines)) + '\n'}
        parts = {}
        for k in self.lines:
            parts.setdefault('notes.txt' if k[0] == 'note' else part_of(k[1]) + '.txt', []).append(k)
        return {'pack.txt': '\n'.join(top + about) + '\n',
                **{part: '\n'.join(top + self._lines(keys)) + '\n' for part, keys in sorted(parts.items())}}

    def _lines(self, keys):
        out = []

        def order(k):
            return [k[0], *[int(x, 16) for x in re.split('[-/]', k[1])], k[2], k[3]]
        done = set()
        for k in sorted((k for k in keys if k[0] == 'note'), key=lambda k: k[1]):
            line = self.lines[k][0]
            out += ['', f'[note {k[1]}]'] + ([f'title = {line["title"]}'] if 'title' in line else [])
            for page in line.get('pages', []):
                out += [f'page = {page[0]}'.rstrip()] + [f'line = {text}'.rstrip() for text in page[1:]]
        for k in sorted((k for k in keys if k[0] != 'note'), key=order):
            if k in done:
                continue
            kind, key, player, scenario = k
            line = self.lines[k][0]
            # the same in A and B: one change for both, so a run that is neither has them too
            other = (kind, key, player, 'b' if scenario == 'a' else 'a')
            if other in self.lines and self.lines[other][0] == line and (
                    kind == 'text' or self._play(player, key, 'a') == self._play(player, key, 'b')):
                done.add(other)
                scenario = None
            out += ['', f'[voice {player}/{key}]' if kind == 'voice' else f'[text {key}]']
            if kind == 'text':
                out.append(f'player = {player}')
            if scenario:
                out.append(f'scenario = {scenario}')
            if kind == 'voice':
                out.append(f'play = {self._play(player, key, scenario or "a")}')
            out += [f'{setting} = {value}' for setting, value in line.items()]
        return out

    def report(self):
        """--check: what is written of each scenario, and what still needs a look."""
        out = []
        for player in sorted({k[2] for k in self.slots if k[0] != 'note'}):
            for s in 'ab':
                done = []
                for kind, what in (('voice', 'spoken lines'), ('text', 'messages')):
                    slots = {k for k in self.slots if k[0] == kind and k[2:] == (player, s)}
                    if slots:
                        done.append(f'{len(slots & set(self.lines))} of {len(slots)} {what}')
                if done:
                    out.append(f'{player.capitalize()} {s.upper()}: {", ".join(done)} written')
        notes = {k for k in self.slots if k[0] == 'note'}
        if notes:
            out.append(f'Notes: {len(notes & set(self.lines))} of {len(notes)} written')
        look = []
        for k, (_, where) in sorted(self.lines.items(), key=lambda x: x[1][1]):
            kind, key, player, s = k
            if kind == 'note':
                continue
            other = (kind, key, player, 'b' if s == 'a' else 'a')
            if other in self.slots and other not in self.lines:
                look.append(f'{where}: nothing for {other[3].upper()}, where the game\'s own line stays')
        if self.asks_heard:
            for key, player in sorted({(k[1], k[2]) for k in self.lines if k[0] == 'voice'} - self.heard):
                look.append(f'[voice {player}/{key}]: not marked as checked by ear')
        return out, look


def folder_name(name):
    return re.sub('[^a-z0-9]+', '_', name.lower()).strip('_') or 'pack'


def ours(path):
    """Whether this tool made the file: only those are ever changed or taken away."""
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.readline().rstrip('\r\n') == MARK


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
    p.add_argument('--split', action='store_true', help='a file for each part of the game, not one pack.txt')
    p.add_argument('--check', action='store_true', help='write nothing: say how much is written and what needs a look')
    a = p.parse_args(argv)
    folder = os.path.join(a.out, folder_name(a.name))
    pack = Pack(folder)
    for sheet in a.sheets:
        try:
            pack.add(sheet)
        except (OSError, zipfile.BadZipFile, KeyError, IndexError, ValueError, ET.ParseError) as e:
            print(f'{sheet} can\'t be read as an .xlsx file ({e}). Nothing was written.')
            return 1
    for what in pack.problems:
        print(what)
    if a.check:
        written, look = pack.report()
        print('\n'.join(look + written))
        print(f'{len(pack.problems) + len(look)} to look at. Nothing was written.')
        return 1 if pack.problems or look else 0
    if not pack.lines:
        print('No new lines were found, so no pack was written.')
        return 1
    files = pack.files(a.name, a.author, a.split, a.host)
    for name in files:
        if os.path.exists(os.path.join(folder, name)) and not ours(os.path.join(folder, name)):
            print(f'{os.path.join(folder, name)} wasn\'t made by this tool, so it is left alone. Choose another --name.')
            return 1
    os.makedirs(folder, exist_ok=True)
    for name, text in files.items():
        with open(os.path.join(folder, name + '.new'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
    for name in files:
        os.replace(os.path.join(folder, name + '.new'), os.path.join(folder, name))
    for name in os.listdir(folder):                 # a part it made before, whose lines are elsewhere or gone now
        if name.endswith('.txt') and name not in files and ours(os.path.join(folder, name)):
            os.remove(os.path.join(folder, name))
    print(f'{len(pack.lines)} new lines, {len(pack.problems)} to look at. Written to {folder if a.split else os.path.join(folder, "pack.txt")}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
