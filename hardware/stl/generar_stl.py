# -*- coding: utf-8 -*-
"""
Generador paramétrico de las piezas impresas del espectrofotómetro.

Uso:   python hardware/stl/generar_stl.py
Salida: los .stl de esta carpeta (orientados para imprimir) y ../modelo3d.html
        (visor autocontenido: todas las piezas en posición de montaje, planes A y B).

Requiere:  python -m pip install numpy manifold3d

Plan A (el del preinforme): rendija -> cubeta -> ventana de 5 mm (pieza 08) -> lámina de rejilla -> detector con rendija.
Plan B: lo mismo + la lupa en la pieza naranja, que enfoca la rendija sobre el detector.
Todos los STL sirven para los dos planes.

Marco de montaje (mm):
  x  a lo largo del haz; 0 = cara INTERIOR de la pared frontal (la del LED)
  y  lateral; 0 = eje óptico; negativo hacia la pared B (la de los agujeros)
  z  altura; 0 = cara superior del piso interior

Lo marcado con  # MEDIR  es un supuesto: cámbialo y vuelve a correr el script.
"""
import base64, json, os, struct
import numpy as np
from manifold3d import Manifold as M

HERE = os.path.dirname(os.path.abspath(__file__))
SEG = 72

# ----------------------------------------------------------------- parámetros
P = dict(
    mdf=5.0,              # grosor del MDF
    ext=237.8,            # lado exterior de la base cuadrada
    alto_ext=97.44,
    zAx=49.5,             # eje óptico sobre el piso (centro del agujero amarillo)
    yB=-125.0,            # cara interior de la pared B (la de los agujeros)
    eje_D=10.0,           # agujero del eje en la pared frontal (taladrar antes de pintar)
    pasa_x=140.0, pasa_z=15.0, pasa_D=16.0,   # pasacables en la pared B (centro)
    x_amarilla=104.7,     # barra amarilla = rejilla
    x_naranja=123.1,      # barra naranja = lupa (solo plan B)
    x_slit=-8.0,          # rendija de entrada, en la carcasa del LED
    f=50.0,               # MEDIR (solo plan B): focal de la lupa
    N=500.0,              # líneas/mm de la rejilla
    pvc_D=42.2,           # tubo de PVC de la rejilla: diámetro exterior
    pvc_Di=38.2,          # medido: diámetro interior del tubo
    pvc_largo=45.1,       # cuánto sobresale de la cara de la amarilla (medido 12-dic), hacia el detector
    ventana_rejilla=5.0,  # ancho horizontal de la ventana (pieza 08; antes la tapa negra)
    # pieza 08: portarrejilla que entra en el extremo del PVC (lado de la cubeta), en lugar
    # de la tapa negra; la lámina de rejilla se pega en su cara del lado del detector
    porta_holg=0.3,       # holgura en diámetro dentro del PVC
    porta_ala_D=48.0, porta_ala_e=2.0,   # ala que apoya en el borde del PVC y en la amarilla
    lamina_W=20.0, lamina_H=28.0, lamina_e=0.4,   # rebaje para la lámina (ancho x alto x fondo)
    # carrusel; las cubetas apoyan en fondo_cub: el haz pasa 10 mm sobre su fondo
    x_cub=55.0, y_car=25.0, r_car=25.0, R_disco=35.5,
    cub=12.5, cub_holg=0.4, fondo_cub=39.5, r_bandera=34.0,
    # motor del carrusel QH4-4276 / STP-42D166: híbrido 1,8°, cuadrado (medidas del 11-dic)
    motor_lado=41.6, motor_alto=33.0,
    motor_boss_D=33.0,    # círculo central de la cara (blanco)
    motor_boss_h=1.5,     # medido: cuánto sobresale ese círculo
    motor_paso=31.0,      # medido: entre agujeros vecinos de la cara
    pinon_D=13.0, pinon_alto=15.32,      # piñón (negro) y su altura sobre la cara (amarillo)
    # TSL2561 (módulo GY-2561, 19 x 14 mm según vendedores)
    tsl_W=19.0, tsl_H=14.0, tsl_e=1.6,
    # ITR9608 (Everlight, DIP-4: 13 x 6 x 10 mm)
    itr_L=13.0, itr_W=6.0, itr_H=10.0,
    # actuador thing:2543293: Case.stl sin cambios; la cremallera (Race.stl, módulo 1)
    # se alarga insertando dientes para que siempre quede holgura dentro de la guía
    rack_dientes_extra=5, d_sensor=27.0,
    y_itr=-19.0,          # ITR del barrido (home = orden 0)
)
P['rack_len'] = 110.8 + P['rack_dientes_extra'] * np.pi
P['L'] = P['ext'] - 2 * P['mdf']                 # 227,8 interior
P['yA'] = P['yB'] + P['L']
P['x_lente'] = P['x_naranja'] - 3.55 + 20.17     # centro del bloque naranja
P['xd'] = P['L'] - 12.5                          # ranura del detector (lo más lejos que cabe)
P['case_back'] = P['xd'] + 4.06                  # cara trasera del Case
P['x_r'] = P['case_back'] - 5.67                 # centro del canal del Case (x de -9,92 a -1,42 desde su cara trasera)
P['yc'] = 19.45                                  # centro del Case a lo largo de y (guía de -10,5 a 49,4)
P['y_pinon_act'] = 32.5 + P['yc'] - 34.735       # piñón del actuador
P['z_rack'] = 28.25                              # canal del Case de z = 24 a 33,5 (base de 3 mm incluida)
P['z_cara_motor'] = P['motor_alto']              # el motor apoya en el piso
P['z_disco'] = P['fondo_cub'] - 2.0              # cara inferior del disco


def theta(lam_nm):
    return np.arcsin(lam_nm * 1e-6 * P['N'])


def y_det(lam_nm, plan='A', f=None):
    """Posición lateral del detector para una longitud de onda."""
    if plan == 'A':
        return -(P['xd'] - P['x_amarilla']) * np.tan(theta(lam_nm))
    f = f or P['f']
    s = P['x_lente'] - P['x_slit']
    v = 1.0 / (1.0 / f - 1.0 / s)
    return -v * np.tan(theta(lam_nm))


P['ys0'] = y_det(550, 'A')                       # sensor en el modelo: plan A, 550 nm
P['ye0'] = P['ys0'] - P['d_sensor']              # extremo de la cremallera

# ----------------------------------------------------------------- primitivas
def box(x0, x1, y0, y1, z0, z1):
    return M.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))


def cylz(x, y, z0, z1, r, seg=SEG, r2=None):
    return M.cylinder(z1 - z0, r, r if r2 is None else r2, seg).translate((x, y, z0))


def cylx(x0, x1, y, z, r, seg=SEG):
    return M.cylinder(x1 - x0, r, r, seg).rotate((0, 90, 0)).translate((x0, y, z))


def cyly(y0, y1, x, z, r, seg=SEG):
    return M.cylinder(y1 - y0, r, r, seg).rotate((-90, 0, 0)).translate((x, y0, z))


def ring(x, y, z0, z1, ri, ro):
    return cylz(x, y, z0, z1, ro) - cylz(x, y, z0 - 1, z1 + 1, ri)


def ringx(x0, x1, y, z, ri, ro):
    return cylx(x0, x1, y, z, ro) - cylx(x0 - 1, x1 + 1, y, z, ri)


def slot_z(x0, y0, x1, y1, z0, z1, r):  # agujero alargado vertical
    return (cylz(x0, y0, z0, z1, r, 32) + cylz(x1, y1, z0, z1, r, 32)).hull()


def polar(cx, cy, r, ang_deg):
    a = np.radians(ang_deg)
    return cx + r * np.cos(a), cy + r * np.sin(a)


def rot_about(m, cx, cy, ang_deg):
    return m.translate((-cx, -cy, 0)).rotate((0, 0, ang_deg)).translate((cx, cy, 0))


# ----------------------------------------------------------------- piezas
def disco_carrusel():
    cx, cy = P['x_cub'], P['y_car']
    zb = P['z_disco']                   # 37,5
    zt = zb + 8.0                       # bolsillos de 6 mm
    d = cylz(cx, cy, zb, zt, P['R_disco'], 128)
    z_pin = P['z_cara_motor'] + P['pinon_alto']
    d = d + cylz(cx, cy, zt - 0.01, z_pin + 1.5, 11.0, 64)             # buje sobre el piñón
    a = P['cub'] + P['cub_holg']
    for k in range(6):
        ang = -90 + 60 * k                                        # k = 0 apunta al haz
        px, py = polar(cx, cy, P['r_car'], ang)
        pocket = box(-a / 2, a / 2, -a / 2, a / 2, P['fondo_cub'], zt + 1)
        d = d - pocket.rotate((0, 0, ang)).translate((px, py, 0))
        for j in range(k + 1):                                   # k+1 puntos = número de cubeta
            t = (j - k / 2) * 2.6
            dx, dy = polar(0, 0, 33.3, ang)
            ux, uy = -np.sin(np.radians(ang)), np.cos(np.radians(ang))
            d = d - cylz(cx + dx + t * ux, cy + dy + t * uy, zt - 0.6, zt + 1, 0.7, 16)
    # alojamiento del piñón Ø13 (abierto arriba para verlo) + 2 prisioneros M3 a 90°
    d = d - cylz(cx, cy, zb - 1, z_pin + 3, P['pinon_D'] / 2 + 0.15, 64)
    zp = z_pin - 3.0
    d = d - cylx(cx, cx + 12, cy, zp, 1.35, 24)
    d = d - cyly(cy, cy + 12, cx, zp, 1.35, 24)
    fx, fy = polar(cx, cy, P['r_bandera'], 90)                        # bandera del ITR, opuesta a la cubeta 1
    d = d + box(fx - 3, fx + 3, fy - 0.75, fy + 0.75, zb - 6.0, zb + 0.1)
    return d, 'flip_x'


def soporte_motor_carrusel():
    """Funda cuadrada + placa superior atornillada a la cara del motor (4 M3 avellanados)."""
    cx, cy = P['x_cub'], P['y_car']
    a = P['motor_lado'] / 2 + 0.3          # holgura 0,3 por lado
    e = 2.5
    zc = P['z_cara_motor']
    zt = P['z_disco'] - 1.0                # 1 mm bajo el disco
    s = box(cx - a - e, cx + a + e, cy - a - e, cy + a + e, 0, zt)
    s = s - box(cx - a, cx + a, cy - a, cy + a, -1, zc)                # hueco del cuerpo
    s = s - cylz(cx, cy, zc - 1, zt + 1, P['motor_boss_D'] / 2 + 0.5, 128)
    h = P['motor_paso'] / 2
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = cx + sx * h, cy + sy * h
            s = s - cylz(x, y, zc - 1, zt + 1, 1.7, 24)
            s = s - cylz(x, y, zt - 1.75, zt + 0.01, 1.7, 24, r2=3.45)   # avellanado 90°
    s = s - box(cx - a - e - 1, cx - a + 1, cy - 12, cy + 12, -1, 16)  # salida de cables (lado -x)
    # esquinas recortadas arriba: por ahí pasa la bandera del disco (r_bandera)
    rc = P['r_bandera'] - 0.75 - 1.0
    s = s - (box(cx - 40, cx + 40, cy - 40, cy + 40, P['z_disco'] - 7.5, zt + 1)
             - cylz(cx, cy, P['z_disco'] - 8, zt + 2, rc, 128))
    for sx in (-1, 1):                                                  # 4 patas en las esquinas
        for sy in (-1, 1):
            px, py = cx + sx * (a + e + 3.5), cy + sy * (a + e + 3.5)
            pad = box(px - 5.5, px + 5.5, py - 5.5, py + 5.5, 0, 3)
            pad = pad + box(min(px, cx + sx * (a + e)) - 0.01, max(px, cx + sx * (a + e)) + 0.01,
                            py - 5.5, py + 5.5, 0, 3)
            pad = pad - cylz(px + sx * 1.5, py + sy * 1.5, -1, 4, 1.7, 24)
            s = s + pad
    return s, 'flip_x'


def soporte_itr(x, y, z_top, ang, base_ext=True):
    """Bolsillo para el ITR9608 con la ranura hacia arriba.
    ang: dirección (grados) del lado largo L, que cruza la ranura."""
    L, W, H = P['itr_L'] + 0.4, P['itr_W'] + 0.4, P['itr_H']
    zf = z_top - H                      # piso del bolsillo
    blk = box(-L / 2 - 2, L / 2 + 2, -W / 2 - 2, W / 2 + 2, 0, zf + 5)
    blk = blk - box(-L / 2, L / 2, -W / 2, W / 2, zf, zf + 6)
    blk = blk - box(-L / 2 + 1, L / 2 - 1, -W / 2 + 0.5, W / 2 - 0.5, -1, zf + 1)   # patas
    blk = blk - box(-L / 2 + 1, L / 2 - 1, -W / 2 - 3, 0, -1, min(6, zf - 1))         # salida de cables
    if base_ext:
        foot = box(-L / 2 - 2, L / 2 + 2, W / 2 + 2 - 0.01, W / 2 + 14, 0, 3)
        foot = foot - cylz(0, W / 2 + 9, -1, 4, 1.7, 24)
        blk = blk + foot
    return blk.rotate((0, 0, ang)).translate((x, y, 0))


def soporte_itr_carrusel():
    fx, fy = polar(P['x_cub'], P['y_car'], P['r_bandera'], 90)
    top = P['z_disco'] - 2.0          # 4 mm de bandera dentro de la ranura
    return soporte_itr(fx, fy, top, 90), 'none'


def carcasa_led():
    z, xs = P['zAx'], P['x_slit']
    pl = box(xs, -P['mdf'], -42, 42, z - 20, z + 20)              # placa contra la pared
    for sg in (-1, 1):
        pl = pl - cylx(xs - 1, 0, sg * 33, z, 1.7, 24)            # M3, usar de plantilla
    pl = pl - box(xs - 1, 0, -1.5, 1.5, z - 6, z + 6)              # ventana de la rendija
    pl = pl - box(xs - 0.01, xs + 0.6, -7, 7, z - 8, z + 8)        # rebaje para las cuchillas
    x0 = xs - 36.0
    ch = box(x0, xs, -14, 32, z - 13, z + 13) - box(x0 + 6, xs + 0.01, -12, 30, z - 11, z + 14)
    ch = ch - cylx(x0 - 1, x0 + 7, 0, z, 5.1, 64)                  # LED de 10 mm
    yr, W = 20.0, P['tsl_W'] + 0.6                                 # TSL2561 de referencia
    rails = box(xs - 4.5, xs, yr - W / 2 - 1.5, yr - W / 2, z - 11, z + 13)
    rails = rails + box(xs - 4.5, xs - P['tsl_e'] - 0.4, yr - W / 2, yr - W / 2 + 1.2, z - 11, z + 13)
    rails = rails + box(xs - 4.5, xs - P['tsl_e'] - 0.4, yr + W / 2 - 1.2, yr + W / 2 + 0.01, z - 11, z + 13)
    return pl + ch + rails, 'led'


def tapa_led():
    z, xs = P['zAx'], P['x_slit']
    x0 = xs - 36.0
    t = box(x0, xs, -14, 32, z + 13, z + 15)
    t = t + box(x0 + 6.3, xs - 0.3 - 4.5, -11.7, 29.7, z + 10, z + 13.01)
    t = t - box(xs - 9, xs - 1, 14, 26, z + 9, z + 16)              # salida del cable de referencia
    return t, 'flip_x'


def base_actuador():
    xr, yc = P['x_r'], P['yc']
    cf, cb = P['case_back'] - 25.22, P['case_back']
    y0, y1 = yc - 29.95, yc + 29.95
    b = box(cf - 30, cb + 2, y0 - 2.4, y1 + 2.4, 0, 3)
    rim = box(cf - 2.2, cb + 2.2, y0 - 2.4, y1 + 2.4, 3, 6) - box(cf - 0.2, cb + 0.2, y0 - 0.2, y1 + 0.2, 2.9, 7)
    b = b + rim
    for yy in (y0 + 8, y1 - 8):
        b = b - slot_z(cf - 27, yy, cf - 7, yy, -1, 4, 1.7)      # ranuras ±10 en x
    yi = P['y_itr']                                               # ITR del barrido (home = orden 0)
    b = b + box(xr - 9, xr + 9, yi - 6, y0, 0, 3)
    b = b + soporte_itr(xr, yi, 18.0, 0, base_ext=False)
    return b, 'none'


def carro_detector():
    xr, ye, z = P['x_r'], P['ye0'], P['z_rack']
    xm = P['xd']
    ys = ye + P['d_sensor']
    zA = P['zAx']
    sl = box(xr - 5.75, xr + 5.75, ye - 2, ye + 12, z - 6.25, z + 6.25)
    sl = sl - box(xr - 3.75, xr + 3.75, ye, ye + 13, z - 4.2, z + 4.2)       # cremallera 7 x 8
    sl = sl - cylx(xr - 8, xr - 3, ye + 6, z, 1.35, 24)                       # prisionero M3 lateral
    fin = box(xr - 0.75, xr + 0.75, ye, ye + 10, 14.0, z - 6.2)               # bandera ITR
    post = box(xr - 5.75, xm + 6, ye - 2, ye + 12, z + 6.2, zA - 9.4)
    hy0, hy1 = ye - 2, ys + 12                    # el portasensor pasa por encima del Case
    W, H = P['tsl_W'] + 0.6, P['tsl_H'] + 0.6
    hold = box(xm, xm + 6, hy0, hy1, zA - 9.5, zA + 9.5)
    hold = hold - box(xm + 1.5, xm + 1.5 + P['tsl_e'] + 0.5, ys - W / 2, ys + W / 2, zA - H / 2, zA + 20)
    hold = hold - box(xm + 1.5 + P['tsl_e'] + 0.5 - 0.01, xm + 7, ys - W / 2 + 1.2, ys + W / 2 - 1.2, zA - H / 2 + 1.2, zA + 20)
    hold = hold - box(xm - 1, xm + 2, ys - 1.5, ys + 1.5, zA - 5, zA + 5)    # ventana
    hold = hold - box(xm - 0.01, xm + 0.6, ys - 8, ys + 8, zA - 8, zA + 8)  # rebaje de cuchillas
    return sl + fin + post + hold, 'carro'


T2543293 = os.environ.get('STL2543293', os.path.join(HERE, 'thing_2543293'))   # Race.stl y Case.stl originales
RACE = os.path.join(T2543293, 'Race.stl')


def cremallera_larga():
    """Race.stl (módulo 1, paso pi) cortada en x = 0 con dientes extra insertados."""
    from manifold3d import Mesh
    v, t = load_stl(RACE)
    u, inv = np.unique(np.round(v, 4), axis=0, return_inverse=True)
    r = M(Mesh(vert_properties=u.astype(np.float32), tri_verts=inv.reshape(-1, 3).astype(np.uint32)))
    dl = P['rack_dientes_extra'] * np.pi
    big = 500
    keep = r ^ box(0, big, -big, big, -big, big)                      # extremo del carro (x hasta 44,8)
    rest = (r ^ box(-big, dl, -big, big, -big, big)).translate((-dl, 0, 0))
    m = keep + rest
    return m.rotate((0, 0, -90)).translate((P['x_r'] - 17.5, P['ye0'] + 44.8, P['z_rack'] - 4)), 'none'


def porta_rejilla():
    """Disco que entra 3,5 mm en el PVC: la cara de la lámina queda en x = x_amarilla."""
    xa, zA, w = P['x_amarilla'], P['zAx'], P['ventana_rejilla']
    x0 = xa - 3.5                                    # borde del PVC (= cara de la amarilla)
    ra = P['porta_ala_D'] / 2
    m = cylx(x0 - P['porta_ala_e'], x0, 0, zA, ra, 96)                       # ala
    m = m + cylx(x0 - 0.01, xa, 0, zA, (P['pvc_Di'] - P['porta_holg']) / 2, 96)  # tapón
    m = m - box(x0 - 3, xa + 1, -w / 2, w / 2, zA - 12, zA + 12)            # ventana vertical
    lw, lh = P['lamina_W'] / 2, P['lamina_H'] / 2
    m = m - box(xa - P['lamina_e'], xa + 1, -lw, lw, zA - lh, zA + lh)      # rebaje de la lámina
    m = m - box(x0 - 3, x0 + 0.01, -1, 1, zA + ra - 2.5, zA + ra + 1)       # muesca: arriba
    return m, 'rejilla'


PARTS = [
    ('01_disco_carrusel', disco_carrusel, 0x4a7bc4, 'car'),
    ('02_soporte_motor_carrusel', soporte_motor_carrusel, 0x6b6f76, 'st'),
    ('03_soporte_itr9608_carrusel', soporte_itr_carrusel, 0x3b3b3b, 'st'),
    ('04_carcasa_led_referencia', carcasa_led, 0x2a2a2a, 'st'),
    ('05_tapa_carcasa_led', tapa_led, 0x444444, 'lid'),
    ('06_base_actuador_con_itr', base_actuador, 0x2d7d4f, 'detF'),
    ('07_carro_detector', carro_detector, 0x55606b, 'detM'),
    ('08_porta_rejilla', porta_rejilla, 0x7a2fb0, 'st'),
    ('09_cremallera_larga', cremallera_larga, 0x1f6b40, 'detM'),
]


# ----------------------------------------------------------------- escena (no se imprime)
def escena():
    """Lista (nombre, grupo, color, opacidad, Manifold) con todo lo que no es STL."""
    T, L, zA = P['mdf'], P['L'], P['zAx']
    H = P['alto_ext'] - T
    yA, yB = P['yA'], P['yB']
    out = []
    add = lambda n, g, c, o, m: out.append((n, g, c, o, m))
    # caja
    add('piso', 'st', 0xb8955c, 1, box(-T, L + T, yB - T, yA + T, -T, 0))
    add('pared frontal', 'walls', 0xc8a46e, 0.22,
        box(-T, 0, yB - T, yA + T, 0, H) - cylx(-T - 1, 1, 0, zA, P['eje_D'] / 2, 48))
    add('agujero eje', 'walls', 0xd62828, 1, ringx(-T - 0.4, 0.4, 0, zA, P['eje_D'] / 2, P['eje_D'] / 2 + 1.5))
    add('pared fondo', 'walls', 0xc8a46e, 0.22, box(L, L + T, yB - T, yA + T, 0, H))
    add('pared A', 'walls', 0xc8a46e, 0.22, box(-T, L + T, yA, yA + T, 0, H))
    px, pz, pr = P['pasa_x'], P['pasa_z'], P['pasa_D'] / 2
    add('pared B', 'walls', 0xc8a46e, 0.22, box(-T, L + T, yB - T, yB, 0, H) - cyly(yB - T - 1, yB + 1, px, pz, pr, 48))
    add('pasacables', 'walls', 0xd62828, 1, cyly(yB - T - 0.4, yB + 0.4, px, pz, pr + 1.5, 48) - cyly(yB - T - 1, yB + 1, px, pz, pr, 48))
    for x in (P['x_amarilla'], P['x_naranja']):
        add('tornillo', 'st', 0x999999, 1, cyly(yB - T - 2, yB + 8, x, 4, 1.5, 24))
    # amarilla + PVC + rejilla
    x0 = P['x_amarilla'] - 3.5
    am = box(x0, x0 + 7, -28.9, 28.9, 0, 78) - cylx(x0 - 1, x0 + 8, 0, zA, 21.5, 96)
    am = am + box(x0, x0 + 7, -120.72, -28.9, 0, 24.84)
    add('amarilla', 'st', 0xf2c21b, 1, am)
    x_tubo = P['x_amarilla'] + 3.5 + P['pvc_largo']
    add('PVC', 'st', 0xdddddd, 0.6, ringx(P['x_amarilla'] - 3.5, x_tubo, 0, zA, P['pvc_Di'] / 2, P['pvc_D'] / 2))
    lw, lh = P['lamina_W'] / 2 - 0.25, P['lamina_H'] / 2 - 0.25
    add('lámina de rejilla', 'st', 0xc9a8ff, 0.7,
        box(P['x_amarilla'] - P['lamina_e'] + 0.05, P['x_amarilla'] + 0.05, -lw, lw, zA - lh, zA + lh))
    # naranja + lupa (plan B)
    xn = P['x_naranja'] - 3.55
    na = box(xn, xn + 40.34, -29.72, 30, 0, zA) - cylx(xn - 1, xn + 42, 0, zA, 20.5, 96)
    na = na + box(xn, xn + 7.1, -124.5, -29.72, 0, 19.76)
    add('naranja', 'B', 0xf07a2a, 1, na)
    add('lupa', 'B', 0xaee3ff, 0.6, cylx(P['x_lente'] - 3, P['x_lente'] + 3, 0, zA, 20, 64))
    # LED y TSL de referencia
    xs = P['x_slit']
    add('LED', 'st', 0xfff6c8, 1, cylx(xs - 38, xs - 24, 0, zA, 5, 32))
    add('TSL ref', 'st', 0x3a3aa0, 1, box(xs - 2.1, xs - 0.5, 20 - P['tsl_W'] / 2, 20 + P['tsl_W'] / 2, zA - 11, zA - 11 + P['tsl_H']))
    # motor del carrusel
    cx, cy = P['x_cub'], P['y_car']
    a = P['motor_lado'] / 2
    zc = P['z_cara_motor']
    add('motor', 'st', 0x7d848c, 1, box(cx - a, cx + a, cy - a, cy + a, 0, zc))
    add('motor boss', 'st', 0x9aa1a8, 1, cylz(cx, cy, zc, zc + P['motor_boss_h'], P['motor_boss_D'] / 2, 96))
    add('piñón', 'car', 0x222222, 1, cylz(cx, cy, zc, zc + P['pinon_alto'], P['pinon_D'] / 2, 24))
    fx, fy = polar(cx, cy, P['r_bandera'], 90)
    top = P['z_disco'] - 2.0
    add('ITR carrusel', 'st', 0x111111, 0.9,
        box(fx - P['itr_W'] / 2, fx + P['itr_W'] / 2, fy - P['itr_L'] / 2, fy + P['itr_L'] / 2, top - P['itr_H'], top))
    # cubetas
    liquids = [0xffffff, 0x1d5fd6, 0x3a7ee8, 0x8fb3f0, 0xe9c21a, 0xd8262f]
    for k in range(6):
        ang = -90 + 60 * k
        px, py = polar(cx, cy, P['r_car'], ang)
        c = box(-6.25, 6.25, -6.25, 6.25, P['fondo_cub'], P['fondo_cub'] + 45)
        c = c - box(-5, 5, -5, 5, P['fondo_cub'] + 1, P['fondo_cub'] + 46)
        add('cubeta', 'car', 0xdfefff, 0.35, c.rotate((0, 0, ang)).translate((px, py, 0)))
        liq = box(-5, 5, -5, 5, P['fondo_cub'] + 1, P['fondo_cub'] + 26)
        add('líquido', 'car', liquids[k], 0.7, liq.rotate((0, 0, ang)).translate((px, py, 0)))
    # detector
    add('ITR barrido', 'detF', 0x111111, 0.9,
        box(P['x_r'] - P['itr_L'] / 2, P['x_r'] + P['itr_L'] / 2, P['y_itr'] - P['itr_W'] / 2, P['y_itr'] + P['itr_W'] / 2, 8, 18))
    ys = P['ys0']
    add('TSL principal', 'detM', 0x3a3aa0, 1,
        box(P['xd'] + 1.6, P['xd'] + 3.2, ys - P['tsl_W'] / 2, ys + P['tsl_W'] / 2, zA - P['tsl_H'] / 2, zA + P['tsl_H'] / 2))
    return out


# ----------------------------------------------------------------- salida
def mesh_arrays(m):
    me = m.to_mesh()
    return np.asarray(me.vert_properties[:, :3], np.float32), np.asarray(me.tri_verts, np.uint32)


def write_stl(path, m):
    v, t = mesh_arrays(m)
    tri = v[t]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    rec = np.zeros(len(t), dtype=np.dtype([('n', '<3f4'), ('v', '<9f4'), ('a', '<u2')]))
    rec['n'] = n
    rec['v'] = tri.reshape(-1, 9)
    with open(path, 'wb') as fh:
        fh.write(b'espectrofotometro'.ljust(80, b' '))
        fh.write(struct.pack('<I', len(t)))
        fh.write(rec.tobytes())


def to_print(m, how):
    if how == 'flip_x':
        m = m.rotate((180, 0, 0))
    elif how == 'led':                 # placa de la pared sobre la cama
        m = m.rotate((0, 90, 0))
    elif how == 'rejilla':             # ala sobre la cama, rebaje de la lámina arriba
        m = m.rotate((0, -90, 0))
    elif how == 'carro':               # manga de la cremallera hacia arriba
        m = m.rotate((90, 0, 0))
    lo, hi = m.bounding_box()[:3], m.bounding_box()[3:]
    return m.translate((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]))


def load_stl(path):
    d = open(path, 'rb').read()
    n = struct.unpack('<I', d[80:84])[0]
    a = np.frombuffer(d[84:], dtype=np.dtype([('n', '<3f4'), ('v', '<9f4'), ('a', '<u2')]), count=n)
    v = a['v'].reshape(-1, 3).astype(np.float32)
    return v, np.arange(len(v), dtype=np.uint32).reshape(-1, 3)


def b64(a):
    return base64.b64encode(np.ascontiguousarray(a).tobytes()).decode()


def main():
    meshes, report, solids = [], [], {}
    for name, fn, color, grp in PARTS:
        m, how = fn()
        solids[name] = m
        pm = to_print(m, how)
        plo = np.array(pm.bounding_box()[:3]); phi = np.array(pm.bounding_box()[3:])
        write_stl(os.path.join(HERE, name + '.stl'), pm)
        v, t = mesh_arrays(m)
        meshes.append(dict(n=name, g=grp, c=color, o=1, v=b64(v), t=b64(t)))
        report.append(f'{name:32s} {str(m.status()):12s} vol {m.volume()/1000:6.1f} cm3  '
                      f'impresión {phi[0]-plo[0]:5.1f} x {phi[1]-plo[1]:5.1f} x {phi[2]-plo[2]:5.1f} mm  '
                      f'cuerpos {len(m.decompose())}')
    for name, grp, color, op, m in escena():
        v, t = mesh_arrays(m)
        meshes.append(dict(n=name, g=grp, c=color, o=op, v=b64(v), t=b64(t)))
    # piezas del thing:2543293, llevadas a su posición de montaje
    ext = T2543293
    maps = {
        'Case': ('detF', 0x2d7d4f, lambda v: np.c_[v[:, 1] + P['case_back'] - 73.26, -v[:, 0] + P['yc'] - 34.735, v[:, 2] + 3]),
    }
    for nm, (grp, col, fmap) in maps.items():
        p = os.path.join(ext, nm + '.stl')
        if os.path.exists(p):
            v, t = load_stl(p)
            meshes.append(dict(n=nm + ' (2543293)', g=grp, c=col, o=1, v=b64(fmap(v).astype(np.float32)), t=b64(t)))
    meta = {k: (float(v) if isinstance(v, (int, float, np.floating)) else v) for k, v in P.items()}
    tpl = open(os.path.join(HERE, 'visor_plantilla.html'), encoding='utf-8').read()
    data = 'window.META = ' + json.dumps(meta) + ';\nwindow.MALLAS = ' + json.dumps(meshes) + ';'
    with open(os.path.join(HERE, '..', 'modelo3d.html'), 'w', encoding='utf-8') as fh:
        fh.write(tpl.replace('/*__DATOS__*/', data))
    print('\n'.join(report))
    for lam in (400, 550, 700):
        print(f"{lam} nm: plan A y = {y_det(lam,'A'):6.1f}   plan B (f={P['f']}) y = {y_det(lam,'B'):6.1f}")


if __name__ == '__main__':
    main()
