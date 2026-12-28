"""Host tests of the upstream inventory refresh, without network access."""
import unittest

import inventory

DOCUMENT = """# Inventory

Snapshot old.

## Entries

"""


def entry(number, title="t", kind="issue"):
    return {"number": number, "title": title, "kind": kind}


class Refresh(unittest.TestCase):
    def test_decisions_survive_and_closed_entries_stay(self):
        first = inventory.merge(DOCUMENT, [entry(1), entry(2, kind="PR")], "d1", "abc")
        decided = first.replace("untriaged |  |", "decline | no |")
        second = inventory.merge(decided, [entry(2, "new title", "PR")], "d2", "abc")
        self.assertIn("| open | new title |", second)
        self.assertIn("| closed | t |", second)
        self.assertEqual(second.count("decline | no |"), 2)
        self.assertIn("Snapshot d2: upstream `abc`, 0 open issues and 1 open pull", second)

    def test_titles_cannot_break_the_table(self):
        text = inventory.merge(DOCUMENT, [entry(3, "a | b [x](y) @someone")], "d", "abc")
        row = inventory.split_row(text.splitlines()[-1])
        self.assertEqual(len(row), len(inventory.COLUMNS))
        self.assertNotIn("@someone", row[2])


if __name__ == "__main__":
    unittest.main()
