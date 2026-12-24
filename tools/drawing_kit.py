# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
"""What tools/drawings.py draws with: thin outlines in one style, for GitHub's light and dark pages. A drawing is a
function of a `Page`, which goes down the page and wraps each text to its room, so no text runs out of its box."""
import math
from html import escape

THEMES = {
    'light': dict(ink='#16181d', soft='#5b606c', line='#a9aeba', path='#1a1fb8', ground='#ffffff'),
    'dark': dict(ink='#e8eaf0', soft='#9ba1af', line='#4d5361', path='#8f9bff', ground='#0d1117'),
}
SANS = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "ui-monospace, SFMono-Regular, Menlo, Consolas, 'DejaVu Sans Mono', monospace"
WIDTH = 860


def grounded(svg, colors):
    """With a ground of its own, so that a picture can be read on any page. A light one takes the dark colours where the browser is dark: a
    click on a picture opens that file, whatever the page around it looked like."""
    style = ''
    if colors == THEMES['light']:
        other = THEMES['dark']
        style = '<style>@media (prefers-color-scheme:dark){%s}</style>\n' % ''.join(
            '[%s="%s"]{%s:%s}' % (a, colors[c], a, other[c]) for c in colors for a in ('fill', 'stroke'))
    return svg.replace('<defs>', '%s<rect width="100%%" height="100%%" fill="%s"/>\n<defs>' % (style, colors['ground']), 1)


# How wide Helvetica's characters are, in thousandths of the size, from the space on.
WIDE = [278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278] + [556] * 10 + [278, 278, 584, 584, 584, 556, 1015,
        667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611,
        278, 278, 278, 469, 556, 333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278,
        556, 500, 722, 500, 500, 500, 334, 260, 334, 584]


def width(words, size, mono=False, bold=False):
    """Room for a text, with some to spare for other fonts."""
    if mono:
        return len(words) * size * 0.605
    return sum(WIDE[ord(ch) - 32] if 32 <= ord(ch) < 127 else 600 for ch in words) * size / 1000 * (1.12 if bold else 1.06)


def wrap(words, room, size, mono=False, bold=False):
    lines = []
    for paragraph in words.split('\n'):
        line = ''
        for word in paragraph.split(' '):
            longer = line + ' ' + word if line else word
            if line and width(longer, size, mono, bold) > room:
                lines.append(line)
                line = word
            else:
                line = longer
        lines.append(line)
    for line in lines:
        if width(line, size, mono, bold) > room + 0.5:
            raise ValueError('no room for %r: %d of %d' % (line, width(line, size, mono, bold), room))
    return lines


class Page:
    """A drawing. `y` is where the next thing goes; `left` and `right` are its edges."""

    def __init__(self, colors, title, spine=False):
        self.c, self.title, self.out, self.y = colors, title, [], 8
        self.left, self.right = (76 if spine else 8), WIDTH - 8
        self.stops, self.spine = [], spine

    # The parts of everything.
    def text(self, x, y, words, size=14, fill='ink', bold=False, anchor='start', mono=False):
        self.out.append('<text x="%g" y="%g" font-size="%g" fill="%s"%s%s%s>%s</text>' % (
            x, y, size, self.c[fill], ' font-weight="600"' if bold else '', ' text-anchor="%s"' % anchor if anchor != 'start' else '',
            ' font-family="%s"' % MONO if mono else '', escape(words, False)))

    def texts(self, x, y, words, room, size=13, fill='soft', bold=False, mono=False, anchor='start', step=None):
        """A wrapped text whose first line stands at y. It gives the place below the last."""
        step = step or round(size * 1.45)
        for line in wrap(words, room, size, mono, bold):
            self.text(x, y, line, size, fill, bold, anchor, mono)
            y += step
        return y

    def line(self, points, stroke='line', tip=False, dash=False, thick=1, start=False):
        self.out.append('<polyline points="%s" fill="none" stroke="%s" stroke-width="%g"%s%s%s/>' % (
            ' '.join('%g,%g' % p for p in points), self.c[stroke], thick, ' stroke-dasharray="4 4"' if dash else '',
            ' marker-end="url(#tip)"' if tip else '', ' marker-start="url(#tip)"' if start else ''))

    def arrow(self, *points, dash=False, both=False):
        self.line(points, 'path', True, dash, 1.5, both)

    def frame(self, x, y, w, h, stroke='line', dash=False, thick=1):
        self.out.append('<rect x="%g" y="%g" width="%g" height="%g" fill="none" stroke="%s" stroke-width="%g"%s/>' % (
            x, y, w, h, self.c[stroke], thick, ' stroke-dasharray="4 4"' if dash else ''))

    def block(self, x, y, w, h, fill='path'):
        self.out.append('<rect x="%g" y="%g" width="%g" height="%g" fill="%s"/>' % (x, y, w, h, self.c[fill]))

    def mark(self, x, y, state, r=6):
        """A filled circle for what is built, a half one for what is partly there, an empty one for what isn't."""
        self.out.append('<circle cx="%g" cy="%g" r="%g" fill="%s" stroke="%s" stroke-width="1.5"/>' % (
            x, y, r, self.c['path'] if state == 2 else 'none', self.c['path'] if state else self.c['soft']))
        if state == 1:
            self.out.append('<path d="M%g,%g A%g,%g 0 0 0 %g,%g z" fill="%s"/>' % (x, y - r, r, r, x, y + r, self.c['path']))

    # What goes down the page.
    def gap(self, h=24):
        self.y += h

    def heading(self, title, words='', room=None):
        self.text(self.left, self.y + 16, title, 16, bold=True)
        if words:
            x = self.left + max(100, width(title, 16, bold=True) + 18)
            end = self.texts(x, self.y + 16, words, (room or self.right) - x, 14)
            self.y = end - 36
        self.y += 30

    def part(self, title, words=''):
        """A numbered part beside the path."""
        y = self.y + 14
        self.stops.append(y)
        self.out.append('<circle cx="30" cy="%g" r="14" fill="none" stroke="%s" stroke-width="1.5"/>' % (y, self.c['path']))
        self.text(30, y + 5, str(len(self.stops)), 14, 'path', True, 'middle')
        self.text(self.left, y + 6, title, 18, bold=True)
        x = self.left + max(100, width(title, 18, bold=True) + 18)
        if words:
            self.text(x, y + 6, *(wrap(words, self.right - x, 14)[:1]), 14, 'soft')
        self.y = y + 26

    def bar(self, title, words, stroke='ink', mono=False):
        """A line of text across the page, in a frame."""
        x = self.left + 11 + max(89, width(title, 14, mono, True) + 18)
        lines = wrap(words, self.right - x - 11, 14)
        h = 40 + 20 * (len(lines) - 1)
        self.frame(self.left, self.y, self.right - self.left, h, stroke)
        self.text(self.left + 11, self.y + 25, title, 14, bold=True, mono=mono)
        for i, words in enumerate(lines):
            self.text(x, self.y + 25 + 20 * i, words, 14, 'soft')
        self.y += h

    def cells(self, items, chain=True, mono=(), state=None, x=None, room=None, gap=None, stroke='line', size=13, ratio=None):
        """Boxes side by side, with arrows between them if they are a chain, or only to those whose numbers `chain` has.
        An item is a title and a text."""
        x = self.left if x is None else x
        room = self.right - x if room is None else room
        gap = (24 if chain else 12) if gap is None else gap
        ratio = ratio or [1] * len(items)
        each = [(room - gap * (len(items) - 1)) * r / sum(ratio) for r in ratio]
        step = round(size * 1.45)
        bodies = [(wrap(title, each[i] - 22 - (18 if state else 0), 14, bold=True), wrap(words, each[i] - 22, size, i in mono) if words else [])
                  for i, (title, words) in enumerate(items)]
        h = max(22 + 18 * (len(t) - 1) + (step * len(b) + 4 if b else 0) for t, b in bodies) + 12
        places = []
        for i, (title, body) in enumerate(bodies):
            self.frame(x, self.y, each[i], h, stroke)
            for k, line in enumerate(title):
                self.text(x + 11, self.y + 22 + 18 * k, line, 14, bold=True)
            if state:
                self.mark(x + each[i] - 16, self.y + 17, state[i])
            for k, line in enumerate(body):
                self.text(x + 11, self.y + 24 + 18 * len(title) + step * k, line, size, 'soft', mono=i in mono)
            if i and (chain is True or (chain and i in chain)):
                self.arrow((x - gap + 3, self.y + h / 2), (x - 3, self.y + h / 2))
            places.append((x, self.y, each[i], h))
            x += each[i] + gap
        self.y += h
        return places

    def back(self, places, words, first=0, last=-1):
        """An arrow from the last box back to the first, below them, with a text."""
        a, b = places[first], places[last]
        low, end, begin = a[1] + a[3], b[0] + b[2] / 2, a[0] + a[2] / 2
        self.arrow((end, low), (end, low + 20), (begin, low + 20), (begin, low + 3), dash=True)
        self.y = self.texts((begin + end) / 2, low + 38, words, end - begin, 13, anchor='middle') - 6

    def notes(self, items, column=None):
        """Short titles with a text each."""
        column = column or max(100, max(width(t, 13, bold=True) for t, _ in items) + 14)
        for title, words in items:
            self.text(self.left, self.y + 13, title, 13, bold=True)
            self.y = self.texts(self.left + column, self.y + 13, words, self.right - self.left - column) - 9

    def table(self, head, rows, share, path=(), arrow=None, mono=(), size=13):
        """A table. `share` has the columns' widths, `path` those in the path's color; an arrow leads to column `arrow`."""
        total = self.right - self.left
        each = [total * s / sum(share) for s in share]
        step = round(size * 1.45)

        def row(cells, bold):
            lines = [wrap(t, each[i] - 22 - (30 if i == arrow else 0), size, i in mono and not bold, bold or i == 0) for i, t in enumerate(cells)]
            h = 10 + step * max(len(b) for b in lines)
            x = self.left
            for i, body in enumerate(lines):
                shift = 30 if i == arrow else 0
                for k, words in enumerate(body):
                    self.text(x + 11 + shift, self.y + 19 + step * k, words, size,
                              'ink' if bold or i == 0 else 'path' if i in path else 'soft', bold, mono=i in mono and not bold)
                if i == arrow and not bold:
                    self.arrow((x + 6, self.y + 15), (x + 32, self.y + 15))
                x += each[i]
            self.y += h
        top = self.y
        if head:
            row(head, True)
            self.line([(self.left, self.y), (self.right, self.y)])
        for i, cells in enumerate(rows):
            if i:
                self.line([(self.left, self.y), (self.right, self.y)])
            row(cells, False)
        self.frame(self.left, top, total, self.y - top)

    def strip(self, rows, label=76, path=(1,), size=12):
        """Rows of short code in columns, each row with a label."""
        count = max(len(r) for _, r in rows)
        each = (self.right - self.left - label) / count
        top = self.y
        for i, (title, row) in enumerate(rows):
            self.text(self.left + 11, self.y + 19, title, 13, bold=True)
            for k, words in enumerate(row):
                wrap(words, each, size, True)
                self.text(self.left + label + each * (k + 0.5), self.y + 18, words, size, 'path' if i in path else 'soft', anchor='middle', mono=True)
            self.y += 27
            if i + 1 < len(rows):
                self.line([(self.left, self.y), (self.right, self.y)])
        for k in range(count):
            self.line([(self.left + label + each * k, top), (self.left + label + each * k, self.y)])
        self.frame(self.left, top, self.right - self.left, self.y - top)

    def bars(self, groups, unit, most, label=250, target=None):
        """Bars from zero: groups of a title and (name, from, to) each. One with from and to is a range."""
        room = self.right - self.left - label - 90
        for title, items in groups:
            self.text(self.left, self.y + 14, title, 14, bold=True)
            self.y += 26
            for name, low, high in items:
                lines = wrap(name, label - 16, 13)
                h = max(24, 19 * len(lines) + 4)
                for k, words in enumerate(lines):
                    self.text(self.left, self.y + 14 + 19 * k, words, 13, 'soft')
                at = self.left + label
                self.block(at, self.y + 3, room * low / most, 14)
                if high > low:
                    self.frame(at + room * low / most, self.y + 3, room * (high - low) / most, 14, 'path')
                self.text(at + room * high / most + 9, self.y + 15, ('%g to %g %s' % (low, high, unit)) if high > low else '%g %s' % (low, unit), 13)
                self.y += h
            self.y += 12

    def legend(self, items):
        x = self.left
        for state, words in items:
            self.mark(x + 6, self.y + 9, state)
            self.text(x + 20, self.y + 14, words, 13, 'soft')
            x += width(words, 13) + 46
        self.y += 24

    def svg(self, alt=''):
        if self.stops and self.spine:
            for a, b in zip(self.stops, self.stops[1:]):
                self.line([(30, a + 14), (30, b - 14)], 'path', thick=1.5)
        h = math.ceil(self.y + 8)
        return grounded('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" font-family="%s" role="img">\n<title>%s</title>\n'
                '<defs><marker id="tip" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="5" markerHeight="5" orient="auto-start-reverse">'
                '<path d="M1,1 L8,5 L1,9" fill="none" stroke="%s" stroke-width="1.6"/></marker></defs>\n%s\n</svg>\n' % (
                    WIDTH, h, WIDTH, h, SANS, escape(self.title), self.c['path'], '\n'.join(self.out)), self.c)
