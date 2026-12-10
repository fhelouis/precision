# FCP PRECISION · brand kit 1.5 (03/12/2026), nello stile dei plugin FCP (BODY, DHRON, HUMAN, SHAPEZ):
# simbolo disegnato a sinistra, logotipo a tratto continuo arrotondato, riga di famiglia "FELICIANO CHIRIACO PLUGINS".
# Simbolo: un mirino (anello) con dentro la forma d'onda del brano; i picchi piu' alti si fermano esattamente sulle due
# linee ambra del tetto (il lavoro del limiter: arrivare al limite senza superarlo). Sfumatura Ice -> Amber.
# uso (da VIXER): python3 -I brand/precision/genera-brand.py -> brand/precision/*.svg + brand-board.html
import os, sys; D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(D)); from _kit import svg, icon, build, CREAM
ICE, AMBER, INK, NIGHT, MIST = '#5DB6E8', '#E8A935', '#13181C', '#0C1013', '#8EA3AE'
def GR(i='pcg', x=200): return (f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="{x}" y2="{x}"><stop offset="0" stop-color="{ICE}"/>'
                               f'<stop offset="1" stop-color="{AMBER}"/></linearGradient>')
BARS = [14, 28, 38, 26, 38, 32, 16]   # meta' altezza di ogni barra; 38 = tocca il tetto
def sym(c, roof=AMBER, bar=None):  # simbolo 200 x 200
    bar = bar or (ICE if c.startswith('url') else c)
    s = f'<circle cx="100" cy="100" r="88" fill="none" stroke="{c}" stroke-width="13"/>'
    s += f'<g stroke="{bar}" stroke-width="11" stroke-linecap="round">'
    s += ''.join(f'<path d="M{46 + i * 18} {100 - h}V{100 + h}"/>' for i, h in enumerate(BARS)) + '</g>'
    s += f'<g stroke="{roof}" stroke-width="7" stroke-linecap="round"><path d="M62 50H138M62 150H138"/></g>'
    return s
def word(c):  # PRECISION, tratto 24, altezza 12..148 (stessa grammatica di DHRON)
    return (f'<g fill="none" stroke="{c}" stroke-width="24" stroke-linecap="round" stroke-linejoin="round">'
            '<path d="M12 148V12H58A34 34 0 0 1 58 80H12"/>'                                   # P
            '<path d="M132 148V12H178A34 34 0 0 1 178 80H132M166 80L210 148"/>'                # R
            '<path d="M326 12H250V148H326M250 80H314"/>'                                      # E
            '<path d="M473.7 27.9A68 68 0 1 0 473.7 132.1"/>'                                  # C
            '<path d="M510 12V148"/>'                                                         # I
            '<path d="M611.5 26A34 34 0 1 0 584 80A34 34 0 1 1 556.5 134"/>'                   # S
            '<path d="M656 12V148"/>'                                                         # I
            '<circle cx="760" cy="80" r="68"/>'                                               # O
            '<path d="M866 148V12L956 148V12"/></g>')                                         # N
FAM = '<text x="14" y="200" fill="{c}" font-family="Raleway, Inter, Helvetica, Arial, sans-serif" font-weight="700" font-size="18" letter-spacing="5">FELICIANO CHIRIACO PLUGINS</text>'
def logo(c, roof, w, fam, bg=None): return svg(1270, 250, f'<g transform="translate(24 25)">{sym(c, roof)}</g><g transform="translate(270 30)">{word(w)}{FAM.format(c=fam)}</g>', bg, GR())
def panel():  # titolo del pannello: simbolo + scritta, senza riga di famiglia
    return svg(1210, 200, f'<g>{sym("url(#pcgP)")}</g><g transform="translate(232 20)">{word(CREAM)}</g>', None, GR('pcgP'))
files = {
 'precision-logo-dark.svg': logo('url(#pcg)', AMBER, CREAM, MIST, INK), 'precision-logo-light.svg': logo('url(#pcg)', AMBER, INK, '#4E5C64', CREAM),
 'precision-logo-mono-light.svg': logo(CREAM, CREAM, CREAM, CREAM), 'precision-logo-mono-dark.svg': logo(INK, INK, INK, INK),
 'precision-symbol.svg': svg(200, 200, sym('url(#pcg)'), None, GR()),
 'precision-logo-panel.svg': panel(),
 'precision-icon.svg': icon(INK, f'<g transform="translate(222 222) scale(2.9)">{sym("url(#pcg)")}</g>', GR()),
}
# file del kit 1.4 (scritta FCP grande) non piu' usati: si tolgono dalla cartella generata
for old in ('precision-logo.svg', 'precision-logo-gradient.svg', 'precision-lockup-dark.svg', 'precision-lockup-light.svg'):
    p = os.path.join(D, old)
    if os.path.exists(p): os.replace(p, os.path.join(D, '_14-' + old))
build(D, 'precision', 'FCP PRECISION', files, [('Ice', ICE, 'accento PRECISION, inizio della sfumatura'), ('Amber', AMBER, 'linee del tetto, legame con FCP'),
  ('Ink', INK, 'fondo, icona'), ('Night', NIGHT, 'fondo della grafica'), ('Mist', MIST, 'testo secondario'), ('Cream', CREAM, 'testo')],
 'Simbolo: un mirino (precisione) con dentro la forma d\'onda del brano. I picchi piu\' alti si fermano esattamente sulle due linee ambra: '
 'e\' il lavoro del limiter e del clipper, portare il master al limite senza superarlo. Logotipo PRECISION a tratto continuo arrotondato come '
 'BODY, DHRON e HUMAN; riga di famiglia Raleway 700 maiuscola. Sfumatura Ice -> Amber. Icona macOS: griglia Apple. '
 'Nel pannello del plugin e nell\'app: precision-logo-panel.svg (simbolo + scritta, piccolo).', ink=INK)
