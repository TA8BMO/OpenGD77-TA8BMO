#!/usr/bin/env python3
# Polish and Italian for the All Mode texts.
# Every text macro that takes the seven languages (Turkish, English, Spanish, Russian,
# German, French, Portuguese) gets two more, Polish and Italian, from tools/lang_pl_it.tsv
# (keyed by the English text). A call that already has nine is left alone.
#   python tools/lang_pl_it.py scan    what is missing from the table, and texts longer than the others
#   python tools/lang_pl_it.py apply   write them into the sources (and the menu tables' missing fields)
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, '..', 'application')
MACROS = ['LANG7C', 'LANG7', 'UM_T', 'UM_E', 'CZ', 'TF', 'APRS_TR', 'LOG_TR', 'NS']
CALL = re.compile(r'\b(' + '|'.join(MACROS) + r')\s*\(')

# The font's remapped glyphs (hardware/HX8353E_charset.h): Polish letters by their index
PL_FONT = {'Ć': 129, 'ć': 130, 'Ą': 131, 'ą': 132, 'Ę': 133, 'ę': 134, 'Ł': 135, 'ł': 136, 'Ń': 137,
           'ń': 139, 'Ś': 140, 'ś': 141, 'Ź': 143, 'ź': 144, 'Ż': 145, 'ż': 146}


def font_code(ch):
    if ch in PL_FONT:
        return PL_FONT[ch]
    c = ord(ch)
    if c < 0x100:
        return c  # ASCII and Latin-1 (Italian accents, ó)
    raise ValueError('no glyph for %r' % ch)


def c_literal(text):
    out = '"'
    for ch in text:
        c = font_code(ch)
        if ch in '"\\':
            out += '\\' + ch
        elif 0x20 <= c < 0x7F:
            out += ch
        else:
            out += '\\%03o' % c  # always three digits: a digit after it stays a digit
    return out + '"'


def decode_literals(arg):
    """The text of an argument made only of string literals, or None."""
    parts = re.findall(r'"((?:\\.|[^"\\])*)"', arg)
    if not parts or re.sub(r'"(?:\\.|[^"\\])*"', '', arg).strip():
        return None
    # each literal on its own: "\xCD""cone" ends the escape where the literal ends
    return ''.join(re.sub(r'\\(?:x([0-9a-fA-F]+)|([0-7]{1,3})|(.))',
                          lambda m: chr(int(m.group(1), 16) & 255) if m.group(1) else
                          (chr(int(m.group(2), 8) & 255) if m.group(2) else
                           {'n': '\n', 'r': '\r', 't': '\t'}.get(m.group(3), m.group(3))), p) for p in parts)


def split_args(s, i):
    """s[i] is '('; the arguments and the index of the closing ')'."""
    depth, args, cur, j, instr, esc = 0, [], '', i, False, False
    while j < len(s):
        ch = s[j]
        if instr:
            cur += ch
            if esc:
                esc = False
            elif ch == '\\':
                esc = True
            elif ch == '"':
                instr = False
        elif ch == '"':
            instr = True
            cur += ch
        elif ch == '(':
            depth += 1
            if depth > 1:
                cur += ch
        elif ch == ')':
            depth -= 1
            if depth == 0:
                args.append(cur.strip())
                return args, j
            cur += ch
        elif ch == ',' and depth == 1:
            args.append(cur.strip())
            cur = ''
        else:
            cur += ch
        j += 1
    raise ValueError('unclosed call')


def load_table():
    table = {}
    with open(os.path.join(HERE, 'lang_pl_it.tsv'), encoding='utf-8') as f:
        for line in f:
            line = line.rstrip('\n')
            if not line or ('\t' not in line):  # a comment line has no tab ("# for TG" is a text)
                continue
            en, pl, it = line.split('\t')
            table[en] = (pl, it)
    return table


def sources():
    for dp, _, fs in os.walk(APP):
        if os.sep + 'languages' in dp:
            continue
        for f in sorted(fs):
            if f.endswith(('.c', '.h')):
                yield os.path.join(dp, f)


def calls(s):
    for m in CALL.finditer(s):
        line = s[s.rfind('\n', 0, m.start()) + 1:m.start()]
        if '#' in line and 'define' in line:
            continue
        args, close = split_args(s, m.end() - 1)
        yield m, args, close


MENU_FIELDS = [  # the fields All Mode added to the menu table, missing in OpenGD77's polish.h and italian.h
    ('games', 'Gry', 'Giochi'), ('aprsLog', 'Dzienniki', 'Registri'), ('userManual', 'Instrukcja', 'Manuale'),
    ('channelZone', 'Ustaw. radia', 'Config. radio'), ('fiveToneContacts', 'Kontakty 5T', 'Contatti 5T'),
    ('p25Test', 'Test P25', 'Test P25'), ('digitalModes', 'Tryby cyfrowe', 'Modi digitali'),
    ('abListen', 'Nasłuch A/B', 'Ascolto A/B'), ('grpChannel', 'Kanały/Strefy', 'Canali/Zone'),
    ('grpTools', 'Narzędzia', 'Strumenti'), ('grpAprs', 'APRS', 'APRS'), ('grpGps', 'GPS i zegar', 'GPS e orologio'),
    ('grpSound', 'Dźwięk', 'Suono'), ('grpDisplay', 'Ekran', 'Display'), ('grpRadio', 'Radio', 'Radio'),
    ('grpSystem', 'System', 'Sistema'), ('logBook', 'APRS/Wyw./Morse', 'APRS/Chiam/Morse'),
    ('toolFiveTone', 'Wywołanie 5T', 'Chiamata 5 toni'), ('toolDmrFinder', 'Wyszuk. DMR', 'Cerca DMR'),
    ('toolMorse', 'Morse', 'Morse'), ('toolFoxHunt', 'Polow. na lisa', 'Caccia volpe'),
]


def menu_tables(write):
    lang = os.path.join(APP, 'include', 'user_interface', 'languages')
    for name, col in (('polish.h', 1), ('italian.h', 2)):
        p = os.path.join(lang, name)
        raw = open(p, 'rb').read()
        nl = b'\r\n' if b'\r\n' in raw else b'\n'
        missing = [f for f in MENU_FIELDS if not re.search(rb'^\s*\.' + f[0].encode() + rb'\s*=', raw, re.M)]
        print('%s: %d menu fields to add' % (name, len(missing)))
        if not missing or not write:
            continue
        add = b''
        for f in missing:
            text = f[col]
            assert len(text) <= 16, text
            add += b'.' + f[0].encode() + b' = "' + bytes(font_code(ch) for ch in text) + b'", // MaxLen 16 (All Mode)' + nl
        end = raw.rindex(b'\n};') + 1
        open(p, 'wb').write(raw[:end] + add + raw[end:])


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else 'scan'
    table = load_table()
    missing, long_ = {}, []
    done = todo = 0
    for p in sources():
        s = open(p, encoding='latin-1').read()
        out, pos, changed = [], 0, False
        for m, args, close in calls(s):
            if len(args) == 9:
                done += 1
                continue
            if len(args) != 7:
                raise SystemExit('%s: %s with %d arguments' % (p, m.group(1), len(args)))
            todo += 1
            en = decode_literals(args[1])
            if (en is None) or (en == ''):  # not a plain text (a table, an expression), or none: the English one
                pl = it = args[1]
            elif en not in table:
                missing.setdefault(en, []).append((os.path.relpath(p, APP), [decode_literals(a) for a in args]))
                continue
            else:
                pl, it = (c_literal(t) for t in table[en])
                others = [decode_literals(a) for i, a in enumerate(args) if i != 3]  # Russian is Cyrillic
                longest = max(len(o) for o in others if o is not None)
                for lang, t in (('PL', table[en][0]), ('IT', table[en][1])):
                    if len(t) > longest:
                        long_.append((lang, en, t, longest, os.path.relpath(p, APP)))
            out.append(s[pos:close] + ', ' + pl + ', ' + it)
            pos = close
            changed = True
        if mode == 'apply' and changed and not missing:
            out.append(s[pos:])
            open(p, 'w', encoding='latin-1', newline='').write(''.join(out))
    print('calls: %d to do, %d already done' % (todo, done))
    for en, where in missing.items():
        print('MISSING %r  %s  %r' % (en, where[0][0], where[0][1]))
    seen = set()
    for lang, en, t, n, f in long_:
        if (lang, en) not in seen:
            seen.add((lang, en))
            print('LONG %s %r -> %r (%d > %d)  %s' % (lang, en, t, len(t), n, f))
    menu_tables(mode == 'apply' and not missing)
    if missing:
        raise SystemExit('%d texts missing from tools/lang_pl_it.tsv: nothing written' % len(missing))


if __name__ == '__main__':
    main()
