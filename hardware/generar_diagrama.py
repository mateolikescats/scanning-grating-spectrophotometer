import sys
out = []
W, H = 1300, 1300
C = dict(v33='#c99700', v5='#f08c00', v12='#d62828', v5m='#8b5a2b', scl='#1c7ed6', sda='#2b8a3e',
         itr='#0c8599', led='#c2255c', mot='#7048e8', uart='#495057', gnd='#111', coil='#555', hb='#e67700',
         v5e='#d9480f')

def esc(s): return s.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
def line(pts, col, w=2.6, dash=None):
    d = ' '.join(f'{x},{y}' for x, y in pts)
    da = f' stroke-dasharray="{dash}"' if dash else ''
    out.append(f'<polyline points="{d}" fill="none" stroke="{col}" stroke-width="{w}" stroke-linejoin="round"{da}/>')
def dot(x, y, col): out.append(f'<circle cx="{x}" cy="{y}" r="4" fill="{col}"/>')
def text(x, y, s, size=12, anchor='start', col='#222', weight='normal', italic=False):
    st = ' font-style="italic"' if italic else ''
    out.append(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" fill="{col}" font-weight="{weight}"{st}>{esc(s)}</text>')
def box(x, y, w, h, title, sub=None, dashed=False, fill='#f8f9fa', ty=None):
    da = ' stroke-dasharray="6 4"' if dashed else ''
    out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="{fill}" stroke="#333" stroke-width="1.5"{da}/>')
    ty = ty if ty is not None else y + h / 2 - (6 if sub else -4)
    text(x + w / 2, ty, title, 13, 'middle', weight='bold')
    if sub: text(x + w / 2, ty + 16, sub, 10.5, 'middle', '#555', italic=True)
def res(x, y, label, vert=False, lx=None, ly=None):
    if vert: out.append(f'<rect x="{x-6}" y="{y-16}" width="12" height="32" fill="#fff" stroke="#222" stroke-width="1.6"/>')
    else: out.append(f'<rect x="{x-16}" y="{y-6}" width="32" height="12" fill="#fff" stroke="#222" stroke-width="1.6"/>')
    if vert: text(lx or x + 10, ly or y + 4, label, 11)
    else: text(lx or x, ly or y - 10, label, 11, 'middle')
def tag(x, y, s, col, anchor='middle'):
    w = 7 * len(s) + 10
    x0 = x - w / 2 if anchor == 'middle' else (x if anchor == 'start' else x - w)
    fg = '#fff' if col in (C['gnd'], C['v12'], C['v5m']) else '#111'
    out.append(f'<rect x="{x0}" y="{y-8}" width="{w}" height="16" rx="8" fill="{col}"/>')
    text(x0 + w / 2, y + 4, s, 10.5, 'middle', fg, 'bold')
def gnd(x, y, anchor='start'): tag(x, y, 'GND', C['gnd'], anchor)
def v33(x, y, anchor='start'): tag(x, y, '3V3', C['v33'], anchor)
def pinL(x, y, s): text(x + 6, y + 4, s, 10.5)          # etiqueta dentro, borde izquierdo
def pinR(x, y, s): text(x - 6, y + 4, s, 10.5, 'end')   # etiqueta dentro, borde derecho

# ---------- zonas ----------
out.append(f'<rect x="925" y="425" width="360" height="652" rx="10" fill="#fff0f0" stroke="#e5a0a0" stroke-dasharray="5 4"/>')
text(1105, 418, 'Zona de 12 V: protoboard aparte, fuera de la caja', 11, 'middle', C['v12'], 'bold')
text(W / 2, 30, 'Cableado del espectrofotómetro — Nucleo-F411RE', 20, 'middle', weight='bold')
text(W / 2, 48, 'Sup. N = posición N (de izquierda a derecha) en la fila superior de la tarjeta. J1, J2, J3 y J6 = sus conectores. Etiquetas GND y 3V3: riel común.', 11.5, 'middle', '#555')

# ---------- Nucleo ----------
box(40, 60, 250, 975, 'NUCLEO-F411RE', 'en la tarjeta Breadboard_NucleoSTM v3', fill='#eef4ff', ty=80)
text(165, 112, 'Consola: USART2 PA2/PA3 por el USB del ST-LINK', 10, 'middle', '#555', italic=True)
P = [(140, 'J2 · GND', C['gnd']), (160, 'J2 · +3V3', C['v33']), (180, 'J2 · +5V (del USB)', C['v5']),
     (225, 'Sup. 8 · PB8 · I2C1_SCL · AF4', C['scl']), (245, 'Sup. 9 · PB9 · I2C1_SDA · AF4', C['sda']),
     (280, 'J1-9 · PH1 · latido', C['hb']), (355, 'J3-6 · PA0 · EXTI0', C['itr']), (465, 'J3-5 · PA1 · EXTI1', C['itr']),
     (560, 'Sup. 20 · PC4 · GPIO', C['led']),
     (640, 'Sup. 18 · PB5 · GPIO (EN)', C['mot']), (760, 'Sup. 17 · PB10 · TIM2_CH3 · AF1', C['mot']), (780, 'Sup. 16 · PA8 · GPIO (DIR)', C['mot']),
     (860, 'J3-1 · PC0', C['mot']), (880, 'J3-2 · PC1', C['mot']), (900, 'J3-3 · PB0', C['mot']), (920, 'J3-4 · PA4', C['mot']),
     (990, 'J6-2 · PC6 · USART6_TX · AF8', C['uart']), (1010, 'J6-3 · PC7 · USART6_RX · AF8', C['uart'])]
for y, s, col in P:
    out.append(f'<rect x="285" y="{y-4}" width="10" height="8" fill="{col}"/>')
    pinR(283, y, s)

gnd(300, 140)
# rieles 3V3 y 5V
line([(290, 160), (330, 160), (330, 510)], C['v33'], 3.2)
line([(290, 180), (352, 180), (352, 425)], C['v5'], 3.2)
text(326, 520, '3V3', 10, 'end', C['v33'], 'bold')

# ---------- I2C ----------
line([(330, 205), (802, 205)], C['v33']); dot(330, 205, C['v33'])
line([(290, 225), (852, 225)], C['scl'])
line([(290, 245), (877, 245)], C['sda'])
text(575, 221, 'SCL · 100 kHz', 10.5, 'middle', C['scl'], 'bold')
text(575, 260, 'SDA', 10.5, 'middle', C['sda'], 'bold')
def tsl(x, title, sub, addr_gnd, oled=False):
    w = 120 if oled else 140
    box(x, 75, w, 75, title, sub, ty=100)
    names = ['VCC', 'GND', 'SCL', 'SDA'] + ([] if oled else ['ADDR'])
    for i, n in enumerate(names):
        px = x + 20 + 25 * i
        text(px, 144, n, 9, 'middle', '#333')
        out.append(f'<rect x="{px-3}" y="148" width="6" height="5" fill="#333"/>')
    vx, gx, sx, dx = x + 20, x + 45, x + 70, x + 95
    line([(vx, 153), (vx, 205)], C['v33']); dot(vx, 205, C['v33'])
    line([(gx, 153), (gx, 166)], C['gnd'], 2); gnd(gx, 174)
    line([(sx, 153), (sx, 225)], C['scl']); dot(sx, 225, C['scl'])
    line([(dx, 153), (dx, 245)], C['sda']); dot(dx, 245, C['sda'])
    if not oled:
        ax = x + 120
        if addr_gnd:
            line([(ax, 153), (ax, 166)], C['gnd'], 2); gnd(ax, 174)
        else:
            text(ax, 168, '× al aire', 9.5, 'middle', '#c00')
tsl(420, 'TSL2561 principal', '0x39 · viaja en el carro', False)
tsl(600, 'TSL2561 referencia', '0x29 · carcasa del LED', True)
tsl(780, 'OLED 1,3"', '0x3C · SH1106', False, oled=True)
text(910, 96, 'Revisa la serigrafía: en las de 1,3"', 10, 'start', '#c00', italic=True)
text(910, 110, 'VCC y GND a veces vienen al revés', 10, 'start', '#c00', italic=True)

line([(290, 280), (395, 280)], C['hb']); text(400, 284, 'LED de la tarjeta · TIM9 (APB2, 100 MHz) conmuta PH1 en su interrupción', 10.5, 'start', C['hb'], 'bold')
# ---------- ITR9608 ----------
def itr(y0, title, sub):
    box(540, y0, 170, 75, title, sub)
    ya, yc = y0 + 18, y0 + 58
    pinL(540, ya, 'A'); pinL(540, yc, 'C')
    pinR(710, ya, 'K'); pinR(710, yc, 'E')
    line([(352, ya), (540, ya)], C['v5']); dot(352, ya, C['v5'])
    res(470, ya, '220 Ω')
    line([(710, ya), (730, ya)], C['gnd'], 2); gnd(732, ya)
    line([(710, yc), (730, yc)], C['gnd'], 2); gnd(732, yc)
    return yc
yc = itr(297, 'ITR9608 carrusel', 'homing: cubeta 1')
line([(290, 355), (540, 355)], C['itr']); dot(420, 355, C['itr'])
line([(420, 355), (420, 400), (330, 400)], C['v33']); dot(330, 400, C['v33']); res(420, 380, '10 kΩ', True)
yc = itr(407, 'ITR9608 barrido', 'homing: orden 0')
line([(290, 465), (540, 465)], C['itr']); dot(420, 465, C['itr'])
line([(420, 465), (420, 510), (330, 510)], C['v33']); res(420, 490, '10 kΩ', True)
text(745, 330, 'Bandera adentro → pin en 1', 10, 'start', '#555', italic=True)

# ---------- LED de medición ----------
line([(290, 560), (650, 560)], C['led']); res(590, 560, '1 kΩ')
out.append('<line x1="650" y1="542" x2="650" y2="578" stroke="#222" stroke-width="4"/>')
line([(650, 550), (672, 535), (672, 520)], '#222', 2)
line([(650, 570), (672, 585), (672, 598)], '#222', 2)
out.append('<polygon points="672,585 661,585 668,576" fill="#222"/>')
gnd(672, 608, 'middle')
text(684, 572, '2N2222', 11, 'start', weight='bold')
text(684, 586, 'C arriba, E a GND', 9.5, 'start', '#555', italic=True)
line([(672, 520), (770, 520)], C['led'])
out.append('<polygon points="800,508 800,532 774,520" fill="#ffd8e8" stroke="#222" stroke-width="1.6"/>')
out.append('<line x1="773" y1="508" x2="773" y2="532" stroke="#222" stroke-width="2.4"/>')
text(787, 548, 'LED (+ a la derecha)', 10, 'middle')
line([(800, 520), (950, 520)], C['v12']); dot(870, 520, C['v12'])
res(910, 520, 'R_set 68 Ω')
box(950, 495, 75, 55, 'LM317', 'corriente', ty=516)
text(946, 516, 'OUT', 9, 'end', '#333'); text(1029, 516, 'IN', 9, 'start', '#333')
line([(987, 550), (987, 570), (870, 570), (870, 520)], C['v12'])
text(992, 566, 'ADJ', 9, 'start', '#333')
line([(1025, 520), (1100, 520)], C['v12']); dot(1100, 520, C['v12'])
text(930, 590, 'R_set = 68 Ω → I ≈ 1,25 V / 68 Ω ≈ 18 mA (1/4 W)', 10, 'middle', '#555', italic=True)

# ---------- A4988 ----------
box(540, 620, 180, 180, 'A4988', 'fuera de la caja', ty=708)
L = ['EN', 'MS1', 'MS2', 'MS3', 'RESET', 'SLEEP', 'STEP', 'DIR']
R = ['VMOT', 'GND', '2B', '2A', '1A', '1B', 'VDD', 'GND']
for i, (a, b) in enumerate(zip(L, R)):
    y = 640 + 20 * i
    pinL(540, y, a); pinR(720, y, b)
line([(290, 640), (540, 640)], C['mot'])
line([(290, 760), (540, 760)], C['mot'])
line([(290, 780), (540, 780)], C['mot'])
for y in (660, 680, 700): line([(540, y), (515, y)], C['v33'], 2)
line([(515, 660), (515, 700)], C['v33'], 2); line([(515, 680), (500, 680)], C['v33'], 2); v33(500, 680, 'end')
text(462, 664, 'micropaso: 1/16', 10, 'end', '#555', italic=True)
text(462, 700, '(o el que elijas)', 10, 'end', '#555', italic=True)
line([(540, 720), (520, 720), (520, 740), (540, 740)], '#222', 2)
text(512, 734, 'unidos', 10, 'end', '#555', italic=True)
line([(720, 640), (1100, 640)], C['v12']); dot(1100, 640, C['v12']); dot(1010, 640, C['v12'])
line([(1010, 640), (1010, 652)], C['v12'])
out.append('<line x1="998" y1="653" x2="1022" y2="653" stroke="#222" stroke-width="2.4"/>')
out.append('<line x1="998" y1="660" x2="1022" y2="660" stroke="#222" stroke-width="2.4"/>')
line([(1010, 660), (1010, 670)], C['gnd'], 2); gnd(1010, 679, 'middle')
text(1028, 661, '100 µF / 25 V', 10.5)
text(1028, 674, 'pegado a VMOT', 9.5, 'start', '#555', italic=True)
line([(720, 660), (738, 660)], C['gnd'], 2); gnd(740, 660)
for i, n in enumerate(['2B', '2A', '1A', '1B']):
    y = 680 + 20 * i
    line([(720, y), (810, y)], C['coil'])
box(810, 668, 135, 64, 'STP-42D166', 'bobinas 1A-1B y 2A-2B', ty=694)
line([(720, 760), (738, 760)], C['v33'], 2); v33(740, 760)
line([(720, 780), (738, 780)], C['gnd'], 2); gnd(740, 780)

# ---------- ULN2003 ----------
box(540, 840, 160, 100, 'ULN2003', '4 LEDs: va afuera', ty=876)
for i, n in enumerate(['IN1', 'IN2', 'IN3', 'IN4']):
    y = 860 + 20 * i
    pinL(540, y, n); line([(290, y), (540, y)], C['mot'])
pinR(700, 860, '+'); pinR(700, 880, '−'); pinR(700, 915, 'motor')
line([(700, 880), (718, 880)], C['gnd'], 2); gnd(720, 880)
line([(700, 915), (790, 915)], C['coil'], 4)
box(790, 895, 125, 42, '28BYJ-48', 'conector de 5 hilos', ty=912)
line([(700, 860), (1100, 860)], C['v12']); dot(1100, 860, C['v12'])
text(900, 853, '12 V directo (28BYJ-48 de 12 V)', 10.5, 'middle', C['v12'], 'bold')
text(1005, 880, '114 Ω por fase → ~105 mA', 10, 'middle', '#555', italic=True)
text(1005, 894, 'IN1–IN4 = 0 en reposo', 10, 'middle', '#555', italic=True)

# ---------- 12 V ----------
line([(1100, 470), (1100, 975), (1080, 975)], C['v12'], 3.4)
text(1112, 600, '12 V', 13, 'start', C['v12'], 'bold')
box(1140, 440, 130, 60, 'Adaptador 12 V', '2 A', ty=465)
line([(1140, 470), (1100, 470)], C['v12'], 3.4)
text(1136, 465, '+', 12, 'end', C['v12'], 'bold')
line([(1205, 500), (1205, 515)], C['gnd'], 2); gnd(1205, 524, 'middle')
text(1213, 512, '−', 12, 'start', '#111', 'bold')

# ---------- ESP32 ----------
box(540, 970, 170, 60, 'ESP32 (fase 2, por J6)', None, dashed=True, ty=985)
pinL(540, 1005, 'RX2 · GPIO16'); pinL(540, 1022, 'TX2 · GPIO17')
line([(290, 990), (520, 990), (520, 1005), (540, 1005)], C['uart'], 2.2, '6 4')
line([(290, 1010), (510, 1010), (510, 1022), (540, 1022)], C['uart'], 2.2, '6 4')
pinR(710, 1000, 'GND'); pinR(710, 1018, '5V (VIN)')
line([(710, 1000), (728, 1000)], C['gnd'], 2); gnd(730, 1000)
# ---------- LM2596 (HW-155): solo para el ESP32 ----------
box(915, 960, 165, 72, 'LM2596 (HW-155)', None, ty=1000)
pinL(915, 975, 'OUT+'); pinL(915, 1018, 'OUT−'); pinR(1080, 975, 'IN+'); pinR(1080, 1018, 'IN−')
line([(915, 975), (775, 975), (775, 1018), (710, 1018)], C['v5e'], 2.6)
text(860, 968, '5,0 V ESP32', 10.5, 'middle', C['v5e'], 'bold')
line([(915, 1018), (903, 1018)], C['gnd'], 2); gnd(901, 1018, 'end')
line([(1080, 1018), (1095, 1018)], C['gnd'], 2); gnd(1097, 1018)
text(1000, 1050, 'CV: 5,0 V en vacío, antes de conectar el ESP32', 10, 'middle', '#555', italic=True)
text(1000, 1064, 'CC al máximo · la 3.ª perilla solo mueve los LEDs', 10, 'middle', '#555', italic=True)
text(420, 984, 'TX → RX', 9.5, 'middle', '#555', italic=True)
text(420, 1024, 'RX ← TX', 9.5, 'middle', '#555', italic=True)

# ---------- leyenda ----------
LY = 1095 - 950
box(790, 950 + LY, 490, 170, '', None, fill='#fff')
text(805, 970 + LY, 'Colores de cable', 12.5, weight='bold')
items = [('3V3', C['v33']), ('5V del USB', C['v5']), ('12 V', C['v12']),
         ('SCL', C['scl']), ('SDA', C['sda']), ('ITR', C['itr']), ('LED', C['led']), ('Motores', C['mot']), ('UART', C['uart']), ('5 V ESP32', C['v5e'])]
for i, (n, col) in enumerate(items):
    x = 805 + (i % 5) * 95; y = 988 + LY + (i // 5) * 18
    line([(x, y - 4), (x + 22, y - 4)], col, 4); text(x + 27, y, n, 10.5)
notas = ['Todas las tierras al mismo riel GND: Nucleo, adaptador −, A4988, ULN2003, LM317 del LED, ITR y TSL.',
         'Nunca llevas 12 V ni 5 V a un pin de señal de la Nucleo. Los pull-ups de los ITR van a 3V3.',
         'El motor del A4988 se conecta y desconecta solo con los 12 V apagados.',
         'J6 (USB-SERIAL): pin 2 PC6, pin 3 PC7, pin 4 GND. El pin 1 no tiene rótulo: mídelo antes de usarlo.',
         'ESP32: 5 V por VIN desde el LM2596 o por su USB, nunca los dos a la vez. Apagado: suelta PC6.']
for i, n in enumerate(notas): text(805, 1032 + LY + 16 * i, n, 10.5)

svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
       f'font-family="Segoe UI, Arial, sans-serif"><rect width="{W}" height="{H}" fill="#fff"/>' + ''.join(out) + '</svg>')
open(sys.argv[1], 'w', encoding='utf-8').write(svg)
print('ok', len(svg))
