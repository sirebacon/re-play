#!/usr/bin/env python3
"""Turns the game's list of names into writers' dialogue sheets (.xlsx), one workbook for each player.

  python3 list_to_sheets.py "<re_story folder>/names_re2.txt" --out "<a folder of your own>"

The list comes from F1 > Play imported games > Your story packs > Write the lists of names. It is made from your own
disc and holds the game's own text, and so do the workbooks this makes: keep them to yourself, and never put them in
the repository. Only the new lines go back into the mod, through sheet_to_pack.py.

Each workbook has a sheet of spoken lines and a sheet of messages, with the columns sheet_to_pack.py reads. Writers fill
in the yellow columns and leave "Pack name" as it is. An existing workbook is never written over, because it may hold
somebody's writing. Python 3.8 or later, nothing else to install."""
import argparse
import os
import re
import sys
import zipfile
from xml.sax.saxutils import escape

ROOM = re.compile(r'==== room ([0-9A-F]+-[0-9A-F]{2})(?: (.*?))?, ([a-z?]+)$', re.I)
PERSON = re.compile(r'\[person [^\]]+\]\s*; ([^,]*)')
TEXT = re.compile(r'\[text ([0-9A-F]+-[0-9A-F]{2})/(\d+)\]\s*; (\(question\) )?(.*)$', re.I)
VOICE = re.compile(r'\[voice ([a-z0-9_]+)/(\d+)/(\d+)\]\s*; script (\d+)(.*)$')
SUBTITLE = re.compile(r'subtitle \[text ([0-9A-F]+-[0-9A-F]{2})/(\d+)\]( \(blank on this disc\))?', re.I)
SECONDS = re.compile(r', ([0-9.]+) s$')
NOTE = re.compile(r'\[note ([^\]]+)\]\s*; (.*), item (\d+), (\d+) pages?$')

SCENARIOS = 'A and B,A only,B only'
SEEN = 'A and B,A only,B only,never'
HEAR = '(spoken only: listen in the game)'


class Room:
    def __init__(self, key, name, player):
        self.key, self.name, self.player = key.upper(), name or '', player.lower()
        self.people, self.texts, self.voices = [], [], []


def read_list(text):
    """The rooms of a names_<game>.txt and its notes: ([Room], [(note, name, item, pages)])"""
    rooms, notes, room, part = [], [], None, ''
    for line in text.splitlines():
        line = line.rstrip()
        if line.startswith('===='):
            m = ROOM.match(line)
            room = Room(*m.groups()) if m else None
            if room:
                rooms.append(room)
            part = '' if m else line
            continue
        if part.startswith('==== notes'):
            m = NOTE.match(line)
            if m:
                notes.append(m.groups())
            continue
        if not room:
            continue
        m = PERSON.match(line)
        if m:
            if m.group(1).strip() and m.group(1).strip() not in room.people:
                room.people.append(m.group(1).strip())
            continue
        m = TEXT.match(line)
        if m:
            room.texts.append((int(m.group(2)), bool(m.group(3)), m.group(4)))
            continue
        m = VOICE.match(line)
        if m:
            player, stage, track, script, rest = m.groups()
            sub = SUBTITLE.search(rest)
            sec = SECONDS.search(rest)
            room.voices.append({'player': player, 'key': f'{stage}/{track}', 'script': int(script),
                                'subtitle': (int(sub.group(2)), bool(sub.group(3))) if sub else None,
                                'seconds': sec.group(1) if sec else '', 'imported': 'NOT IMPORTED' not in rest})
    return rooms, notes


def sheets_for(player, rooms):
    """The rows of one player's workbook: [(sheet name, columns, rows)]. A column is (heading, width, kind):
    kind 'w' is for writers (yellow), 'p' the pack name, '' as it came from the disc."""
    spoken_cols = [('Room', 7, ''), ('Room name', 22, ''), ('People in the room', 22, ''), ('Script', 7, ''),
                   ('Original subtitle (your disc)', 40, ''), ('Scenario', 11, 'w'), ('Seconds', 8, ''),
                   ('Who speaks', 12, 'w'), ('New line in A', 45, 'w'), ('New line in B', 45, 'w'),
                   ('Notes', 30, 'w'), ('Time', 8, 'w'), ('Checked by ear', 10, 'w'), ('Pack name', 20, 'p')]
    cap = player.capitalize()
    message_cols = [('Room', 7, ''), ('Room name', 22, ''), ('Number', 8, ''), ('Kind', 16, ''),
                    ('Original (your disc)', 50, ''), (f'{cap} sees it in', 12, 'w'), (f'New: {cap} A', 45, 'w'),
                    (f'New: {cap} B', 45, 'w'), ('Notes', 30, 'w'), ('Pack name', 18, 'p')]
    spoken, messages, seen, also = [], [], {}, {}
    for room in rooms:
        if room.player != player:
            continue
        said = {n: words for n, _, words in room.texts}
        with_voice = {}
        for v in room.voices:
            name = f"[voice {v['player']}/{v['key']}]"
            if v['subtitle']:
                with_voice.setdefault(v['subtitle'][0], name)
            if name in seen:                               # a line the stage shares: once, where it is first heard
                if room.key not in also[name] and room.key != seen[name][0]:
                    also[name].append(room.key)
                continue
            original = HEAR
            if v['subtitle'] and not v['subtitle'][1] and v['subtitle'][0] in said:
                original = said[v['subtitle'][0]]
            row = [room.key, room.name, ', '.join(room.people), v['script'], original, 'A and B', v['seconds'],
                   '', '', '', '' if v['imported'] else 'Not imported: the game has no sound for it', '', '', name]
            seen[name], also[name] = row, []
            spoken.append(row)
        for n, question, words in room.texts:
            kind = 'question' if question else 'message'
            if n in with_voice:
                kind = f'subtitle of {with_voice[n][1:-1]}'
            messages.append([room.key, room.name, n, kind, words, 'A and B', '', '', '',
                             f'[text {room.key}/{n}]'])
    for name, rooms_too in also.items():
        if rooms_too:
            seen[name][10] = '. '.join(x for x in (seen[name][10], 'Also heard in ' + ', '.join(rooms_too)) if x)
    return [('Spoken lines', spoken_cols, spoken), ('Messages', message_cols, messages)]


def notes_sheet(notes):
    """The notes' sheet: each note's name and pages as the list has them, with room for a new title and new pages."""
    return ('Notes (files)', [('Name', 30, ''), ('Item', 7, ''), ('Pages', 7, ''), ('New title', 30, 'w'),
                              ('New pages', 70, 'w'), ('Ideas', 40, 'w'), ('Pack name', 22, 'p')],
            [[name, int(item), int(pages), '', '', '', f'[note {n}]'] for n, name, item, pages in notes])


README = [
    'How to use this workbook',
    '',
    'Write new lines in the yellow columns. An empty cell keeps the game\'s own line. Leave "Pack name" as it is: it says '
    'which line a row changes.',
    'Spoken lines: a new line silences the old voice and shows your words as a subtitle, with "Who speaks" before them. '
    'A WAV recording can take its place later (see the guide).',
    'Messages: at most 199 letters, plain letters only. A question keeps its own answers.',
    'Notes (files): "New title" renames a note (at most 47 letters). "New pages" replaces all of its pages: one cell, a '
    'new line in the cell (Alt+Enter) for each line, and a line of --- between pages. A page holds 12 lines and 600 '
    'letters. Keep any code or hint a puzzle needs. Read the old pages in the game: the list has only their names.',
    'Scenario and "sees it in": the game\'s files don\'t say whether a line is heard in A, B or both, so every row starts '
    'as "A and B". Set "A only" or "B only" where a line belongs to one scenario; "never" leaves a message out.',
    '"Seconds" is how long the original voice runs, when the list was written with lengths. Scenes keep their time, so '
    'a new line should be readable in it.',
    '"Time" changes how long a new line takes: seconds, like 4.5, or "read" to wait until its words can be read. Some '
    'scenes go on at a set time whatever it says. "Checked by ear": put yes once you have heard the old line, so you '
    'know what the new one answers.',
    '',
    'When it is done: python3 tools/story/sheet_to_pack.py "RE2 Leon.xlsx" "RE2 Claire.xlsx" --name "..." --out <folder>',
    '',
    'This workbook holds text from your own disc. Keep it to yourself: don\'t share it or put it in the repository. '
    'Only the pack that sheet_to_pack.py makes, with your new lines, goes into the mod.',
]


def _cell(ref, value, style):
    s = f' s="{style}"' if style else ''
    if value == '' or value is None:
        return f'<c r="{ref}"{s}/>'
    if isinstance(value, int):
        return f'<c r="{ref}"{s}><v>{value}</v></c>'
    value = ''.join(c for c in str(value) if c in '\t\n' or c >= ' ')
    return f'<c r="{ref}"{s} t="inlineStr"><is><t xml:space="preserve">{escape(value)}</t></is></c>'


def _col(k):
    return 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'[k]


def _sheet(cols, rows, filter_index=None):
    styles = {'': 2, 'w': 3, 'p': 4}
    out = ['<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">']
    if cols:
        out.append('<sheetViews><sheetView workbookViewId="0"><pane ySplit="1" topLeftCell="A2" activePane="bottomLeft" '
                   'state="frozen"/></sheetView></sheetViews>')
        out.append('<cols>' + ''.join(f'<col min="{k + 1}" max="{k + 1}" width="{w}" customWidth="1"/>'
                                      for k, (_, w, _) in enumerate(cols)) + '</cols>')
        out.append('<sheetData><row r="1">' + ''.join(_cell(f'{_col(k)}1', h, 1) for k, (h, _, _) in enumerate(cols)) + '</row>')
        for n, row in enumerate(rows, 2):
            out.append(f'<row r="{n}">' + ''.join(_cell(f'{_col(k)}{n}', v, styles[cols[k][2]]) for k, v in enumerate(row)) + '</row>')
        out.append('</sheetData>')
        last = f'{_col(len(cols) - 1)}{len(rows) + 1}'
        out.append(f'<autoFilter ref="A1:{last}"/>')
        checks = []
        for k, (h, _, _) in enumerate(cols):
            choices = SCENARIOS if h == 'Scenario' else SEEN if h.endswith('sees it in') else 'yes' if h == 'Checked by ear' else None
            if choices and rows:
                ref = f'{_col(k)}2:{_col(k)}{len(rows) + 1}'
                checks.append(f'<dataValidation type="list" allowBlank="1" showErrorMessage="1" sqref="{ref}">'
                              f'<formula1>"{choices}"</formula1></dataValidation>')
        if checks:
            out.append(f'<dataValidations count="{len(checks)}">' + ''.join(checks) + '</dataValidations>')
    else:
        out.append('<cols><col min="1" max="1" width="120" customWidth="1"/></cols><sheetData>')
        for n, line in enumerate(rows, 1):
            out.append(f'<row r="{n}">' + _cell(f'A{n}', line, 1 if n == 1 else 2) + '</row>')
        out.append('</sheetData>')
    out.append('</worksheet>')
    return ''.join(out)


STYLES = ('<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'
          '<fonts count="2"><font><sz val="11"/><name val="Calibri"/></font><font><b/><sz val="11"/><name val="Calibri"/></font></fonts>'
          '<fills count="5"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill>'
          '<fill><patternFill patternType="solid"><fgColor rgb="FFD9D9D9"/></patternFill></fill>'
          '<fill><patternFill patternType="solid"><fgColor rgb="FFFFF2CC"/></patternFill></fill>'
          '<fill><patternFill patternType="solid"><fgColor rgb="FFEDEDED"/></patternFill></fill></fills>'
          '<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders>'
          '<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>'
          '<cellXfs count="5"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>'
          '<xf numFmtId="0" fontId="1" fillId="2" borderId="0" xfId="0" applyFont="1" applyFill="1" applyAlignment="1">'
          '<alignment wrapText="1" vertical="top"/></xf>'
          '<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0" applyAlignment="1"><alignment wrapText="1" vertical="top"/></xf>'
          '<xf numFmtId="0" fontId="0" fillId="3" borderId="0" xfId="0" applyFill="1" applyAlignment="1">'
          '<alignment wrapText="1" vertical="top"/></xf>'
          '<xf numFmtId="0" fontId="0" fillId="4" borderId="0" xfId="0" applyFill="1" applyAlignment="1"><alignment vertical="top"/></xf>'
          '</cellXfs><cellStyles count="1"><cellStyle name="Normal" xfId="0" builtinId="0"/></cellStyles>'
          '</styleSheet>')


def write_book(path, sheets):
    """sheets: [(name, columns or None, rows)]; a sheet without columns is a page of lines."""
    main = 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'
    rel = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships'
    pkg = 'http://schemas.openxmlformats.org/package/2006/relationships'
    ct = 'application/vnd.openxmlformats-officedocument.spreadsheetml'
    names = []
    for i, (name, cols, rows) in enumerate(sheets):
        if cols:
            last = f'{_col(len(cols) - 1)}${len(rows) + 1}'
            names.append(f'<definedName name="_xlnm._FilterDatabase" localSheetId="{i}" hidden="1">'
                         f"'{escape(name)}'!$A$1:${last}</definedName>")
    with zipfile.ZipFile(path + '.new', 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('[Content_Types].xml',
                   '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                   '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                   '<Default Extension="xml" ContentType="application/xml"/>'
                   f'<Override PartName="/xl/workbook.xml" ContentType="{ct}.sheet.main+xml"/>'
                   f'<Override PartName="/xl/styles.xml" ContentType="{ct}.styles+xml"/>' +
                   ''.join(f'<Override PartName="/xl/worksheets/sheet{i}.xml" ContentType="{ct}.worksheet+xml"/>'
                           for i in range(1, len(sheets) + 1)) + '</Types>')
        z.writestr('_rels/.rels', f'<Relationships xmlns="{pkg}"><Relationship Id="r1" Type="{rel}/officeDocument" '
                                  'Target="xl/workbook.xml"/></Relationships>')
        z.writestr('xl/workbook.xml', f'<workbook xmlns="{main}" xmlns:r="{rel}"><sheets>' + ''.join(
            f'<sheet name="{escape(n)}" sheetId="{i}" r:id="r{i}"/>' for i, (n, _, _) in enumerate(sheets, 1)) + '</sheets>' +
            (f'<definedNames>{"".join(names)}</definedNames>' if names else '') + '</workbook>')
        z.writestr('xl/_rels/workbook.xml.rels', f'<Relationships xmlns="{pkg}">' + ''.join(
            f'<Relationship Id="r{i}" Type="{rel}/worksheet" Target="worksheets/sheet{i}.xml"/>'
            for i in range(1, len(sheets) + 1)) +
            f'<Relationship Id="r{len(sheets) + 1}" Type="{rel}/styles" Target="styles.xml"/></Relationships>')
        z.writestr('xl/styles.xml', STYLES)
        for i, (_, cols, rows) in enumerate(sheets, 1):
            z.writestr(f'xl/worksheets/sheet{i}.xml', _sheet(cols, rows))
    os.replace(path + '.new', path)


def main(argv=None):
    p = argparse.ArgumentParser(description="Turns the game's list of names into writers' dialogue sheets.")
    p.add_argument('list', help='names_re2.txt from the re_story folder')
    p.add_argument('--out', default='.', help='where the workbooks go: a folder of your own, not the repository')
    p.add_argument('--game', default='RE2', help='the start of each workbook\'s name')
    a = p.parse_args(argv)
    try:
        with open(a.list, encoding='utf-8', errors='replace') as f:
            rooms, notes = read_list(f.read())
    except OSError as e:
        print(f'{a.list} can\'t be read ({e}).')
        return 1
    players = []
    for room in rooms:
        if room.player != '?' and room.player not in players:
            players.append(room.player)
    if not players:
        print(f'{a.list} has no rooms. Write the lists of names in the game again, with the game imported.')
        return 1
    os.makedirs(a.out, exist_ok=True)
    made = 0
    for player in players:
        path = os.path.join(a.out, f'{a.game} {player.capitalize()}.xlsx')
        if os.path.exists(path):
            print(f'{path} is already there and may hold somebody\'s writing, so it is left alone. Move it or choose another --out.')
            continue
        sheets = sheets_for(player, rooms)
        lines = sum(len(rows) for _, _, rows in sheets)
        book = [('Read me', None, README)] + sheets
        if notes:
            book.append(notes_sheet(notes))
        write_book(path, book)
        print(f'{path}: {len(sheets[0][2])} spoken lines, {len(sheets[1][2])} messages')
        made += lines > 0
    return 0 if made else 1


if __name__ == '__main__':
    sys.exit(main())
