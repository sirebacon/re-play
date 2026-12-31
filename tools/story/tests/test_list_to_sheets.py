"""list_to_sheets.py on a made-up list of names, and its workbooks read back by sheet_to_pack.py."""
import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import list_to_sheets as tool  # noqa: E402
import sheet_to_pack as pack  # noqa: E402

LIST = """\
# re2:logic/broken: can't be read

==== room 1-01 Gun shop, leon
[person kendo]  ; Kendo, re2:enemy/em48, placed 2 times
[person zombie]  ; Zombie, re2:enemy/em10, placed 1 time
[text 1-01/2]  ; Made-up words on a counter.
[text 1-01/5]  ; (question) Take it?@00
[text 1-01/7]  ; A shown subtitle.
[voice leon/1/3]  ; script 4, subtitle [text 1-01/13] (blank on this disc), 2.5 s
[voice leon/1/4]  ; script 4, subtitle [text 1-01/7]
[voice leon/0/9]  ; script 6, no subtitle, NOT IMPORTED

==== room 1-02, leon
[voice leon/0/9]  ; script 1, no subtitle
[text 1-02/0]  ; A Tab\tand <angle> & sign.

==== room 1-01 Gun shop, claire
[text 1-01/2]  ; Her counter.
[voice claire/1/3]  ; script 4, no subtitle

==== notes
[note memo]  ; Memo, item 52, 2 pages

==== looks: whom a [person] can look like
look = re2:marvin  ; Marvin
"""


class Sheets(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.at = self.tmp.name
        self.list = os.path.join(self.at, 'names_re2.txt')
        with open(self.list, 'w', encoding='utf-8') as f:
            f.write(LIST)

    def run_tool(self, *args):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            code = tool.main([self.list, '--out', os.path.join(self.at, 'out'), *args])
        return code, said.getvalue()

    def test_workbooks(self):
        code, said = self.run_tool()
        self.assertEqual(code, 0, said)
        self.assertIn('RE2 Leon.xlsx: 3 spoken lines, 4 messages', said)
        self.assertIn('RE2 Claire.xlsx: 1 spoken lines, 1 messages', said)
        leon = os.path.join(self.at, 'out', 'RE2 Leon.xlsx')
        books = dict(pack.read_xlsx(leon))
        self.assertEqual(list(books), ['Read me', 'Spoken lines', 'Messages', 'Notes (files)'])
        spoken = [r for _, r in books['Spoken lines']]
        self.assertEqual(spoken[0]['N'], 'Pack name')
        self.assertEqual([r['N'] for r in spoken[1:]], ['[voice leon/1/3]', '[voice leon/1/4]', '[voice leon/0/9]'])
        self.assertEqual(spoken[1]['E'], tool.HEAR)                       # blank on the disc: listen
        self.assertEqual(spoken[1]['G'], '2.5')
        self.assertEqual(spoken[2]['E'], 'A shown subtitle.')
        self.assertEqual(spoken[1]['C'], 'Kendo, Zombie')
        self.assertIn('Not imported', spoken[3]['K'])
        self.assertIn('Also heard in 1-02', spoken[3]['K'])                # the shared line is listed once
        messages = [r for _, r in books['Messages']]
        self.assertEqual(messages[0]['F'], 'Leon sees it in')
        self.assertEqual([(r['D'], r['J']) for r in messages[1:]],
                         [('message', '[text 1-01/2]'), ('question', '[text 1-01/5]'),
                          ('subtitle of voice leon/1/4', '[text 1-01/7]'), ('message', '[text 1-02/0]')])
        self.assertEqual(messages[4]['E'], 'A Tab\tand <angle> & sign.')
        self.assertNotIn('Her counter.', str(books['Messages']))      # Claire's rooms are in her own workbook
        # an empty workbook makes no pack: every row keeps the original
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(pack.main([leon, '--out', self.at]), 1)
        self.assertIn('No new lines', said.getvalue())
        self.assertNotIn('isn\'t a name', said.getvalue())

    def test_filled_in(self):
        """Rows as a writer fills them in become the pack sheet_to_pack.py writes."""
        rooms, notes = tool.read_list(LIST)
        sheets = tool.sheets_for('leon', rooms)
        spoken, messages = sheets[0][2], sheets[1][2]
        spoken[0][7], spoken[0][8], spoken[0][9] = 'Aya', 'Umbrella again.', 'Not again.'
        spoken[0][11], spoken[0][12] = 'read', 'yes'
        messages[0][6], messages[0][5] = 'A note on the counter.', 'A only'
        notes_sheet = tool.notes_sheet(notes)
        notes_sheet[2][0][3], notes_sheet[2][0][4] = 'Memo to Aya', 'Officer Brea,\n\nThe desk is yours.\n---\nSee you at roll call.'
        path = os.path.join(self.at, 'filled.xlsx')
        tool.write_book(path, [('Read me', None, tool.README)] + sheets + [notes_sheet])
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(pack.main([path, '--name', 'Aya', '--out', self.at]), 0, said.getvalue())
        with open(os.path.join(self.at, 'aya', 'pack.txt'), encoding='utf-8') as f:
            text = f.read()
        self.assertIn('[voice leon/1/3]\nscenario = a\nplay = off\nsubtitle = Aya: Umbrella again.\ntime = read\n', text)
        self.assertIn('[voice leon/1/3]\nscenario = b\nplay = off\nsubtitle = Aya: Not again.\ntime = read\n', text)
        self.assertIn('[text 1-01/2]\nplayer = leon\nscenario = a\nsay = A note on the counter.\n', text)
        self.assertIn('[note memo]\ntitle = Memo to Aya\npage = Officer Brea,\nline =\nline = The desk is yours.\n'
                      'page = See you at roll call.\n', text)
        self.assertNotIn('Made-up words', text)                            # the disc's own words never go in the pack

    def test_never_written_over(self):
        self.assertEqual(self.run_tool()[0], 0)
        code, said = self.run_tool()
        self.assertEqual(code, 1)
        self.assertIn('left alone', said)
        with open(self.list, 'w') as f:
            f.write('nothing here\n')
        self.assertIn('has no rooms', self.run_tool('--game', 'X')[1])


if __name__ == '__main__':
    unittest.main()
