"""sheet_to_pack.py on made-up sheets, as Excel, Google Sheets (shared strings) and this project's own writer (inline) save them."""
import contextlib
import io
import os
import sys
import tempfile
import unittest
import zipfile
from xml.sax.saxutils import escape

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import sheet_to_pack as tool  # noqa: E402

SPOKEN = ['Scenario', 'Seconds', 'Who speaks', 'New line in A', 'New line in B', 'Notes', 'Pack name']
MESSAGES = ['Leon sees it in', 'Claire sees it in', 'New: Leon A', 'New: Leon B', 'New: Claire A', 'New: Claire B', 'Pack name']
NS = 'xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"'
RNS = 'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'


def book(path, sheets, shared=False):
    strings = []

    def cell(ref, v):
        if v == '':
            return f'<c r="{ref}"/>'
        if isinstance(v, (int, float)):
            return f'<c r="{ref}"><v>{v}</v></c>'
        if not shared:
            return f'<c r="{ref}" t="inlineStr"><is><t>{escape(v)}</t></is></c>'
        strings.append(v)
        return f'<c r="{ref}" t="s"><v>{len(strings) - 1}</v></c>'
    with zipfile.ZipFile(path, 'w') as z:
        for i, (_, rows) in enumerate(sheets, 1):
            z.writestr(f'xl/worksheets/sheet{i}.xml', f'<worksheet {NS}><sheetData>' + ''.join(
                f'<row r="{n}">' + ''.join(cell('ABCDEFGHIJ'[k] + str(n), v) for k, v in enumerate(row)) + '</row>'
                for n, row in enumerate(rows, 1)) + '</sheetData></worksheet>')
        z.writestr('xl/workbook.xml', f'<workbook {NS} {RNS}><sheets>' + ''.join(
            f'<sheet name="{n}" sheetId="{i}" r:id="r{i}"/>' for i, (n, _) in enumerate(sheets, 1)) + '</sheets></workbook>')
        z.writestr('xl/_rels/workbook.xml.rels', '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">' + ''.join(
            f'<Relationship Id="r{i}" Target="{"/xl/" if shared else ""}worksheets/sheet{i}.xml"/>' for i in range(1, len(sheets) + 1)) + '</Relationships>')
        if shared:                      # one string in two pieces, as a cell with a bold word is kept
            z.writestr('xl/sharedStrings.xml', f'<sst {NS}>' + ''.join(
                f'<si><r><t xml:space="preserve">{escape(s[:3])}</t></r><r><t xml:space="preserve">{escape(s[3:])}</t></r><rPh><t>no</t></rPh></si>' for s in strings) + '</sst>')


class Sheets(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.at = self.tmp.name

    def run_tool(self, *books, shared=False, name='My pack', more=()):
        paths = []
        for i, sheets in enumerate(books):
            paths.append(os.path.join(self.at, f'{i}.xlsx'))
            book(paths[-1], sheets, shared)
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            code = tool.main([*paths, '--name', name, '--author', 'Us', '--out', self.at, *more])
        path = os.path.join(self.at, tool.folder_name(name), 'pack.txt')
        text = ''
        if os.path.exists(path):
            with open(path, encoding='utf-8') as f:
                text = f.read()
        return code, text, said.getvalue()

    def test_both_kinds(self):
        for shared in (False, True):
            code, text, said = self.run_tool([
                ('Spoken lines', [SPOKEN, ['A and B', 4, 'Kendo', 'Who\u2019s there?', 'Get out.', '', '[voice leon/1/3]'],
                                  ['A and B', 4, 'Kendo', 'Same', 'Same', '', '[voice leon/1/10]'],
                                  ['A and B', 4, '', '', '', 'only a note', '[voice leon/1/4]']]),
                ('Messages', [MESSAGES, ['A and B', 'A and B', 'One', 'One', 'Two', '', '[text 1-0E/13]']])], shared=shared)
            self.assertEqual(code, 0, said)
            self.assertEqual(text.split('\n', 5)[5], '\n[text 1-0E/13]\nplayer = claire\nscenario = a\nsay = Two\n'
                             '\n[text 1-0E/13]\nplayer = leon\nsay = One\n'
                             "\n[voice leon/1/3]\nscenario = a\nplay = off\nsubtitle = Kendo: Who's there?\n"
                             '\n[voice leon/1/3]\nscenario = b\nplay = off\nsubtitle = Kendo: Get out.\n'
                             '\n[voice leon/1/10]\nplay = off\nsubtitle = Kendo: Same\n')
            self.assertIn('format = 1\ngame = re2\nname = My pack\nauthor = Us\n', text)
            self.assertIn('7 new lines, 0 to look at', said)

    def test_host(self):
        rows = [('Spoken lines', [SPOKEN, ['A and B', 4, 'Aya', 'Hello.', '', '', '[voice leon/1/3]']])]
        code, text, said = self.run_tool(rows, more=('--host', 'pe1'))
        self.assertEqual(code, 0, said)
        self.assertIn('format = 1\ngame = re2\nhost = pe1\nname = My pack\n', text)
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            self.run_tool(rows, more=('--host', 'PE 1'))

    def test_notes(self):
        """A note's new title and pages; a workbook made before, whose first heading is Note, is read too."""
        for first in ('Pack name', 'Note'):
            head = ['Name', 'Item', 'Pages', 'New title', 'New pages', 'Ideas', first]
            if first == 'Note':
                head = [first] + head[:-1]
            def row(*cells):
                cells = list(cells)
                return [cells[-1]] + cells[:-1] if first == 'Note' else cells
            code, text, said = self.run_tool([('Notes (files)', [head,
                row('Memo', 52, 2, 'Memo to Aya', '\nDear Aya,\r\n\nRoom 3.\n\n---\n\n  Bye.  \n---\n', '', '[note memo]'),
                row('Diary', 53, 1, '', 'One page.', '', '[note diary]'),
                row('Long', 54, 1, 'x' * 48, '\n'.join(['l'] * 13), '', '[note long]'),
                row('Wide', 55, 1, 'Fine', 'y' * 601, '', '[note wide]'),
                row('Untouched', 56, 1, '', '', 'just an idea', '[note untouched]')])])
            self.assertEqual(code, 0, said)
            self.assertIn('\n[note diary]\npage = One page.\n\n[note memo]\ntitle = Memo to Aya\npage = Dear Aya,\nline =\n'
                          'line = Room 3.\npage = Bye.\n', text)
            self.assertIn('\n[note wide]\ntitle = Fine\n', text)
            self.assertNotIn('[note long]', text)
            self.assertNotIn('untouched', text)
            self.assertIn('48 letters long', said)
            self.assertIn('page 1 has 13 lines', said)
            self.assertIn('page 1 has 601 letters', said)
        with contextlib.redirect_stdout(io.StringIO()) as said:
            tool.main([os.path.join(self.at, '0.xlsx'), '--check'])
        self.assertIn('Notes: 3 of 5 written', said.getvalue())

    def test_mistakes(self):
        code, text, said = self.run_tool([
            ('S', [SPOKEN, ['A only', 1, 'Ada', '', 'never heard', '', '[voice leon/3/1]'],
                   ['A and B', 1, 'Ada', 'x' * 196, 'y' * 60, '', '[voice leon/3/2]'],
                   ['A and B', 1, 'Ada', 'Ada: Caf\u00e9?\n Yes.', '', '', '[voice leon/3/3]'],
                   ['A and B', 1, 'Ada', 'z', '', '', 'changed']]),
            ('M', [['A title above'], MESSAGES, ['never', 'B only', 'a', '', 'b', 'c', '[text 1-01/1]'], ['', '', 'caf\u00e9', '', '', '', '[text 1-01/2]']])])
        self.assertEqual(code, 0)
        for part in ('S, row 2, "new line in b": this line is never heard in B', 'S, row 3, "new line in a": 201 letters long', 'a lot to read. Used',
                     '"changed" isn\'t a name', 'M, row 3, "new: leon a": Leon never sees this in A', "can't show \u00e9"):
            self.assertIn(part, said)
        self.assertEqual(text.count('['), 3)
        self.assertIn('subtitle = Ada: Caf\u00e9? Yes.', text)          # a subtitle can, and the name isn't put twice
        self.assertIn('scenario = b\nsay = c\n', text)

    def test_writers(self):
        """Two writers' copies become one pack; where both wrote the same line, the first is used and it says so."""
        row = ['A and B', 4, '', '', '', '', '[voice claire/1/3]']
        one, two = list(row), list(row)
        one[3], two[3], two[4] = 'First', 'Second', 'Hers'
        code, text, said = self.run_tool([('S', [SPOKEN, one])], [('S', [SPOKEN, two])])
        self.assertEqual(code, 0)
        self.assertIn('scenario = a\nplay = off\nsubtitle = First\n', text)
        self.assertIn('scenario = b\nplay = off\nsubtitle = Hers\n', text)
        self.assertIn('1.xlsx, S, row 2, "new line in a": different words for the same line as in 0.xlsx', said)

    def test_recordings(self):
        os.makedirs(os.path.join(self.at, 'my_pack'))
        for name in ('leon_1_3_b.wav', 'leon_1_4.wav'):
            open(os.path.join(self.at, 'my_pack', name), 'wb').close()
        _, text, _ = self.run_tool([('S', [SPOKEN, ['A and B', 4, '', 'x', 'x', '', '[voice leon/1/3]'], ['A and B', 4, '', 'x', 'x', '', '[voice leon/1/4]']])])
        self.assertIn('scenario = a\nplay = off\n', text)
        self.assertIn('scenario = b\nplay = leon_1_3_b.wav\n', text)
        self.assertIn('[voice leon/1/4]\nplay = leon_1_4.wav\n', text)

    TIMED = SPOKEN[:-1] + ['Time', 'Checked by ear', 'Pack name']

    def test_times(self):
        def row(time, track, a='Hello there.', b=''):
            return ['A and B', 1, 'Aya', a, b, '', time, '', f'[voice leon/1/{track}]']
        code, text, said = self.run_tool([('S', [self.TIMED, row(4.5, 1), row('read', 2, 'x' * 100, 'x' * 100), row('4,25', 3), row('4.4000000000000004', 4),
                                                 row('soon', 5), row(0, 6), row(121, 7), row(3, 8, ''), row(1, 9, 'x' * 30), row('', 10)])])
        self.assertEqual(code, 0)
        for track, time in ((1, '4.5'), (3, '4.25'), (4, '4.4')):
            self.assertIn(f'[voice leon/1/{track}]\nscenario = a\nplay = off\nsubtitle = Aya: Hello there.\ntime = {time}\n', text)
        self.assertIn('[voice leon/1/2]\nplay = off\nsubtitle = Aya: ' + 'x' * 100 + '\ntime = read\n', text)   # one for A and B
        self.assertEqual(text.count('time = '), 5)                       # a wrong or empty one leaves the voice's own
        for n, part in ((6, "isn't a time"), (7, "isn't a time"), (8, "isn't a time"), (9, 'no new line in this row')):
            self.assertIn(f'S, row {n}, "time": ' if n == 9 else f'S, row {n}, "time"', said)
            self.assertIn(part, said)
        self.assertIn('row 10, "new line in a": 35 letters for 1 seconds', said)
        self.assertNotIn('row 3,', said)                                 # "read" gives a long line its time
        self.assertIn('5 to look at', said)

    def test_split(self):
        def lines(*names):
            return [('S', [SPOKEN] + [['A and B', 4, '', 'New', 'New', '', n] for n in names if 'voice' in n]),
                    ('M', [MESSAGES] + [['A and B', '', 'New', '', '', '', n] for n in names if 'text' in n])]
        folder = os.path.join(self.at, 'my_pack')
        code, text, said = self.run_tool(lines('[voice leon/1/3]', '[voice leon/0/2]', '[text 1-0E/13]', '[text A-05/0]', '[voice leon/6/1]'), more=['--split'])
        self.assertEqual(code, 0, said)
        self.assertEqual(sorted(os.listdir(folder)), ['0_shared.txt', '1_streets_and_station.txt', '6_lab.txt', 'a_more.txt', 'pack.txt'])
        self.assertEqual(text, tool.MARK + '\nformat = 1\ngame = re2\nname = My pack\nauthor = Us\n')
        with open(os.path.join(folder, '1_streets_and_station.txt')) as f:
            self.assertEqual(f.read(), tool.MARK + '\nformat = 1\ngame = re2\n\n[text 1-0E/13]\nplayer = leon\nscenario = a\nsay = New\n'
                             '\n[voice leon/1/3]\nplay = off\nsubtitle = New\n')
        # made again: a part with no lines left goes, and what somebody wrote by hand never does
        with open(os.path.join(folder, 'notes.txt'), 'w') as f:
            f.write('format = 1\n')
        self.run_tool(lines('[voice leon/6/1]'), more=['--split'])
        self.assertEqual(sorted(os.listdir(folder)), ['6_lab.txt', 'notes.txt', 'pack.txt'])
        _, text, _ = self.run_tool(lines('[voice leon/6/1]'))             # and back to one file
        self.assertEqual(sorted(os.listdir(folder)), ['notes.txt', 'pack.txt'])
        self.assertIn('[voice leon/6/1]', text)
        with open(os.path.join(folder, '6_lab.txt'), 'w') as f:
            f.write('mine\n')
        code, _, said = self.run_tool(lines('[voice leon/6/1]'), more=['--split'])
        self.assertTrue(code == 1 and 'left alone' in said)
        with open(os.path.join(folder, '6_lab.txt')) as f:
            self.assertEqual(f.read(), 'mine\n')

    def test_check(self):
        rows = [self.TIMED, ['A and B', 4, '', 'x', '', '', '', '', '[voice leon/1/3]'], ['A only', 4, '', 'x', '', '', '', 'yes', '[voice leon/1/4]'],
                ['A and B', 4, '', '', '', '', '', '', '[voice leon/1/5]']]
        text = ['M', [MESSAGES, ['A and B', 'never', 'x', 'x', '', '', '[text 1-01/1]']]]
        code, pack, said = self.run_tool([('S', rows), text], more=['--check'])
        self.assertTrue(code == 1 and not pack and not os.path.exists(os.path.join(self.at, 'my_pack')))
        self.assertEqual(said, 'S, row 2, "new line in a": nothing for B'.join(['0.xlsx, ', ", where the game's own line stays\n"]) +
                         '[voice leon/1/3]: not marked as checked by ear\n'
                         'Leon A: 2 of 3 spoken lines, 1 of 1 messages written\nLeon B: 0 of 2 spoken lines, 1 of 1 messages written\n'
                         '2 to look at. Nothing was written.\n')
        rows[1][4], rows[1][7] = 'y', 'yes'
        self.assertEqual(self.run_tool([('S', rows), text], more=['--check'])[0], 0)

    def test_nothing_is_lost(self):
        filled = [('S', [SPOKEN, ['A and B', 4, '', 'x', '', '', '[voice leon/1/3]']])]
        self.assertEqual(self.run_tool(filled)[0], 0)
        self.assertEqual(self.run_tool(filled)[0], 0)                    # its own is made again
        code, text, said = self.run_tool([('S', [SPOKEN, ['A and B', 4, '', '', '', '', '[voice leon/1/3]']])])
        self.assertTrue(code == 1 and 'subtitle = x' in text and 'No new lines' in said)
        self.assertIn('no "Pack name" column', self.run_tool([('S', [['Room'], ['1']])])[2])
        path = os.path.join(self.at, 'my_pack', 'pack.txt')
        with open(path, 'w') as f:
            f.write('format = 1\n; by hand\n')
        code, text, said = self.run_tool(filled)
        self.assertTrue(code == 1 and 'by hand' in text and 'left alone' in said)
        with open(os.path.join(self.at, 'bad.xlsx'), 'w') as f:
            f.write('not a zip')
        with contextlib.redirect_stdout(said := io.StringIO()):
            self.assertEqual(tool.main([os.path.join(self.at, 'bad.xlsx'), '--out', self.at]), 1)
        self.assertIn("can't be read", said.getvalue())


if __name__ == '__main__':
    unittest.main()
