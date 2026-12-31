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
