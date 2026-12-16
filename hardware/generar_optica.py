"""Vista superior de la prueba óptica (plan A) con los puntos de control.
Uso: python hardware/generar_optica.py hardware/diagrama_optica.svg
Cotas en mm, marco del modelo (DISENO §2): x a lo largo del haz, y lateral (negativo hacia la pared B)."""
import math, sys

D, XG, XD, XC = 110.6, 104.7, 215.3, 55.0      # rejilla→detector, rejilla, rendija detector, cubeta
N = 500e3                                      # líneas por metro
TUBO_R, TUBO_FIN = 19.1, 153.3

def X(x): return 110 + (x + 20) * 2.2
def Y(y): return 70 + (55 - y) * 2.2

o = []
def ln(x1, y1, x2, y2, col='#555', w=1.2, da=''):
    o.append(f'<line x1="{X(x1):.1f}" y1="{Y(y1):.1f}" x2="{X(x2):.1f}" y2="{Y(y2):.1f}" stroke="{col}" stroke-width="{w}"'
             + (f' stroke-dasharray="{da}"' if da else '') + '/>')
def tx(x, y, s, size=12, anc='start', col='#222', bold=False):
    o.append(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anc}" fill="{col}"'
             + (' font-weight="bold"' if bold else '') + f'>{s}</text>')
def rect(x1, y1, x2, y2, fill='none', col='#555', w=1, da=''):
    o.append(f'<rect x="{X(x1):.1f}" y="{Y(y2):.1f}" width="{X(x2)-X(x1):.1f}" height="{Y(y1)-Y(y2):.1f}" fill="{fill}" stroke="{col}" stroke-width="{w}"'
             + (f' stroke-dasharray="{da}"' if da else '') + '/>')
def marca(n, x, y):
    o.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="10" fill="#1c7ed6"/>')
    tx(x, y + 4.5, str(n), 12, 'middle', '#fff', True)

def ypos(lam):                                 # posición en el detector para λ (nm), orden −1 hacia la pared B
    return -D * math.tan(math.asin(N * lam * 1e-9))

tx(30, 28, 'Prueba óptica, vista desde arriba (plan A, cotas en mm)', 17, bold=True)
tx(30, 48, 'Todo a 49,5 mm del piso. Cuarto oscuro, LED encendido, tarjeta blanca.', 12, col='#555')

# paredes y eje
ln(0, 55, 0, -55, '#8b5a2b', 4); tx(X(0) + 4, Y(52), 'pared frontal', 11, col='#8b5a2b')
ln(227.8, 55, 227.8, -55, '#8b5a2b', 4); tx(X(227.8) - 4, Y(52), 'pared del fondo', 11, 'end', '#8b5a2b')
ln(-20, 0, 230, 0, '#aaa', 0.8, '4 4'); tx(X(185), Y(0) - 5, 'eje', 11, col='#888')
tx(X(8), Y(-52), '↓ hacia la pared B', 11, col='#888')

# fuente
rect(-21, -11, 0, 11, '#fbf7ee', '#8b5a2b', 1, '3 3')                     # carcasa 04 + tapa 05
o.append(f'<path d="M{X(-19):.1f},{Y(5):.1f} H{X(-14):.1f} A{2.2*5:.1f},{2.2*5:.1f} 0 0 1 {X(-14):.1f},{Y(-5):.1f} H{X(-19):.1f} Z" '
         'fill="#fff3bf" stroke="#c99700" stroke-width="1.5"/>')                # LED de 10 mm (cúpula hacia +x)
ln(-19.5, 6, -19.5, -6, '#c99700', 2)
for a, b in ((0.25, 7), (-0.25, -7)): ln(-8, a, -8, b, '#222', 2.4)       # cuchillas de la rendija de entrada
rect(-18, 7.5, -12, 10.5, '#d3f9d8', '#2b8a3e')                            # TSL2561 de referencia
tx(X(-21) - 4, Y(2) , 'LED 10 mm', 11, 'end', '#8a6d00', True)
tx(X(-21) - 4, Y(-4), '~18 mA (PC4)', 10, 'end', '#777')
tx(X(-21) - 4, Y(10), 'TSL ref 0x29', 10, 'end', '#2b8a3e', True)
tx(X(0) - 5, Y(-11) + 14, 'rendija 0,5 mm', 10, 'end', '#222')
tx(X(0) - 5, Y(-11) + 27, 'x = −8 · carcasa 04', 10, 'end', '#777')
ln(-12, 4, -15, 7.5, '#f2c94c', 1, '2 2')                                   # luz directa al TSL de referencia
# haz desde la rendija hasta la rejilla
for s in (-2.5, 2.5): ln(-8, 0, XG, s, '#f2c94c', 1.4)
for s in (-4, 4): ln(-12.5, 0, -8, s * 0.06, '#f2c94c', 1.4)
# cubeta
rect(XC - 6.5, -6.5, XC + 6.5, 6.5, '#e7f5ff', '#1c7ed6'); tx(X(XC), Y(9), 'cubeta', 11, 'middle', '#1c7ed6')
tx(X(XC), Y(-11), 'x = 55', 10, 'middle', '#777')
# rejilla y tubo
rect(XG, -TUBO_R, TUBO_FIN, TUBO_R, '#f8f9fa', '#999', 1, '3 3'); tx(X(TUBO_FIN), Y(-TUBO_R) + 14, 'tubo PVC', 10, 'end', '#777')
ln(XG, -12, XG, 12, '#7a2fb0', 4); tx(X(XG), Y(31), 'rejilla en la 08', 11, 'middle', '#7a2fb0', True)
tx(X(XG), Y(25), 'x = 104,7 · ventana de 5 mm', 10, 'middle', '#777')

# órdenes difractados
cols = [(400, '#7b2cbf'), (550, '#2b8a3e'), (700, '#d62828')]
ln(XG, 0, XD, 0, '#999', 1.6)
for lam, c in cols:
    y = ypos(lam)
    ln(XG, 0, XD, y, c, 1.6)
    ln(XG, 0, XD, -y, c, 0.8, '3 3')
# plano del detector
ln(XD, 50, XD, -50, '#222', 2)
tx(X(XD) - 4, Y(-50) + 14, 'tarjeta en x = 215,3', 11, 'end', '#222', True)
o.append(f'<circle cx="{X(XD):.1f}" cy="{Y(0):.1f}" r="4" fill="#fff" stroke="#555"/>')
tx(X(227.8) + 10, Y(0) + 4, 'orden 0 (blanco) · y = 0', 11)
for lam, c in cols:
    y = ypos(lam)
    o.append(f'<circle cx="{X(XD):.1f}" cy="{Y(y):.1f}" r="4" fill="{c}"/>')
    tx(X(227.8) + 10, Y(y) + 4, f'{lam} nm · y = {y:.1f}'.replace('.', ','), 11, col=c, bold=True)
tx(X(227.8) + 10, Y(32), 'reflejo simétrico: no se usa', 10, col='#999')

# puntos de control
marca(1, X(XC), Y(-20)); marca(2, X(XG), Y(-26)); marca(3, X(XD) - 24, Y(-47))

# pasos
L = [('1', 'Mancha del LED centrada en la cubeta (y = 0) y a 49,5 mm del piso. Si no, endereza el LED.'),
     ('2', 'La mancha cubre la ventana de la 08. Líneas de la rejilla verticales (muesca arriba).'),
     ('3', 'Orden 0 en y = 0 y arcoíris del lado de la pared B, violeta cerca y rojo lejos.'),
     ('', 'Arcoíris vertical → gira la 08 90°. Inclinado → gírala unos grados. Orden 0 corrido → fuente fuera del eje.'),
     ('', 'Posiciones escaladas → otra rejilla: N = sen(atan(y_verde / 110,6)) / 550 nm.'),
     ('', 'Orden: primero sin cuchillas (más luz); luego rendijas de 0,5 mm; luego cubeta con agua; al final atornillar.')]
y0 = Y(-55) + 40
for i, (n, s) in enumerate(L):
    yy = y0 + 22 * i
    if n: marca(n, 42, yy - 4)
    tx(60, yy, s, 12, col='#222' if n else '#555')

H = int(y0 + 22 * len(L) + 10)
svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 810 {H}" width="810" height="{H}" '
       f'font-family="Segoe UI, Arial, sans-serif"><rect width="810" height="{H}" fill="#fff"/>' + ''.join(o) + '</svg>')
open(sys.argv[1] if len(sys.argv) > 1 else 'diagrama_optica.svg', 'w', encoding='utf-8').write(svg)
print('ok', len(svg))
