"""Base 81's more places of a pack's own (op1f_rack_places), the tree's side: the header declares the count behind base
80's, the recipe exports it, the effects unit defines it and runs every place through the three helpers, and the docs
name it. The behaviour (places 8 to 31, the fifth pack's answer) is the unit's: an emulated unit's round shows it."""
import json
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def strip_comments(text):
    return re.sub(r"//[^\n]*", "", text)


def body(text, signature):
    """The text between the braces of the function whose definition starts with `signature`."""
    start = text.index(signature)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at + 1:i]
    raise AssertionError("no end of " + signature)


MARK = 'extern "C" const unsigned op1f_rack_places OP1F_NAMED("op1f_rack_places");'
RACK_CALLS = (
    'extern "C" int op1f_rack_ready(',
    'extern "C" int op1f_rack_run(',
    'extern "C" int op1f_rack_place(',
    'extern "C" int op1f_rack_kept(',
    'extern "C" int op1f_rack_page(',
    'extern "C" int op1f_rack_page_show(',
)


class RackPlaces(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.effects = strip_comments(read("module", "build_r6d_effects.cpp"))

    def test_header_declares_the_count_after_base_80(self):
        header = read("module", "build_r6e_card.h")
        self.assertEqual(header.count(MARK), 1)
        at = header.index("// Base 81:")
        self.assertIn(MARK, header[at:])
        self.assertLess(header.index('extern "C" const unsigned op1f_key_pass_1 OP1F_NAMED("op1f_key_pass_1");'), at)
        self.assertLess(header.index("// Base 80:"), at)
        self.assertRegex(header, r"OP1F_RACK_PLACES = 8\b")

    def test_recipe_exports_it_behind_base_80(self):
        recipe = json.loads(read("packs", "base.json"))
        exports = recipe["exports"]
        self.assertEqual(exports.count("op1f_rack_places"), 1)
        self.assertLess(exports.index("op1f_key_pass_1"), exports.index("op1f_rack_places"))

    def test_effects_define_it(self):
        e = self.effects
        self.assertRegex(e, r"const u32 op1f_rack_places = RACK_PLACES_MOST;")
        self.assertRegex(e, r"RACK_PLACES_MOST = 32\b")
        self.assertRegex(e, r"RACK_MORE_TABLES = 4\b")

    def test_every_which_range_check_is_the_most(self):
        for sig in RACK_CALLS:
            b = body(self.effects, sig)
            self.assertIn("RACK_PLACES_MOST", b, sig)
            self.assertIsNone(re.search(r"which\s*>=?\s*\(u32\)RACK_PLACES\b(?!_)", b), sig)
            self.assertIsNone(re.search(r"\bRACK_PLACES\b(?!_)", b), sig)

    def test_places_are_reached_through_the_helpers(self):
        e = self.effects
        for name, helper in (("rack_current", "rack_cur_at"), ("rack_asked", "rack_asked_at"), ("rack_tried", "rack_tried_at")):
            rest = e
            decl = re.findall(r"^static [^\n]*\b%s\[[^\n]*;[^\n]*\n" % name, rest, re.M)
            self.assertEqual(len(decl), 1, name)
            rest = rest.replace(decl[0], "")
            helper_sig = re.search(r"^static [^\n(]*\b%s\(" % helper, rest, re.M).group(0)
            hb = body(rest, helper_sig)
            self.assertRegex(hb, r"\b%s\[" % name)
            rest = rest.replace(hb, "")
            if name == "rack_current":
                for sig in ("static void rack_look() {", "static int rack_idle(u32 i) {"):
                    lb = body(rest, sig)
                    self.assertRegex(lb, r"\b%s\[" % name, sig)
                    self.assertIn("rack_more_current", lb, sig)
                    rest = rest.replace(lb, "")
            self.assertIsNone(re.search(r"\b%s\[" % name, rest), name)

    def test_run_and_take_order(self):
        run = body(self.effects, 'extern "C" int op1f_rack_run(')
        tried = run.index("rack_tried_at(")
        self.assertRegex(run[tried:], r"^[^\n]*\n\s*if \(tried == 0\) return OP1F_NOT_HERE;")
        first_write = run.index("*tried =")
        self.assertLess(run.index("if (tried == 0) return OP1F_NOT_HERE;"), first_write)
        take = body(self.effects, "static EFFECTS_APART int rack_more_take(")
        clear = take.index("rack_more_tried[t][w] = 0;")
        barrier = take.index("BARRIER();")
        write = take.index("rack_more[slot] =")
        self.assertLess(clear, barrier)
        self.assertLess(barrier, write)
        self.assertEqual(take.count("rack_more[slot] ="), 1)

    def test_rack_name_has_no_division(self):
        b = body(self.effects, "static EFFECTS_APART void rack_name(")
        self.assertNotIn("/", b)
        self.assertNotIn("%", b)

    def test_docs_name_it(self):
        level8 = read("docs", "level-8.md")
        self.assertIn("`op1f_rack_places`", level8)
        base = read("docs", "base.md")
        self.assertIn("`op1f_rack_places`", base)
        row = re.search(r"\n\| 81 \| \[[^\]]*\]\(#([^)]+)\)[^\n]*`op1f_rack_places`[^\n]*\|\n", base)
        self.assertIsNotNone(row)
        anchors = set()
        for h in re.findall(r"^#+ (.+)$", base, re.M):
            a = re.sub(r"[^a-z0-9 \-]", "", h.strip().lower()).replace(" ", "-")
            anchors.add(a)
        self.assertIn(row.group(1), anchors)


if __name__ == "__main__":
    unittest.main()
