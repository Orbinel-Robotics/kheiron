"""Dati multibody di Kheiron: masse, baricentri, tensori d'inerzia per membro, coppie statiche,
rigidezze dei tratti in plastica e file URDF.

Ingressi (estratti dal modello Fusion in hardware/cad/):
  dati/inerzie.json  volume, baricentro e inerzie di ogni corpo (Fusion, densità acciaio di default)
  dati/sezioni.json  sezioni dei membri tagliate a fette sottili
Uscite: dati/multibody.json, kheiron.urdf
Uso: python3 -I genera.py
"""
import json, math, os

QUI = os.path.dirname(os.path.abspath(__file__))
bodies = json.load(open(os.path.join(QUI, 'dati', 'inerzie.json')))
sec = json.load(open(os.path.join(QUI, 'dati', 'sezioni.json')))

RHO_PETG = 1.27e-3                            # kg/cm3, PETG pieno
FILL = {'min': 0.55, 'nom': 0.75, 'max': 1.0}  # frazione piena dei pezzi stampati
SERVO_KG = 0.055                              # STS3215, dato di catalogo
STALL_NM = 30 * 0.0980665                     # 30 kg·cm a 12 V, catalogo
SPEED = math.radians(60) / 0.222              # 0,222 s/60° a 12 V, catalogo
G = 9.81
TCP = (287, 0, 275)                           # punto di presa in posa di riposo, mm
PAY = 0.1                                     # carico utile di progetto, kg
RP = 12.0                                     # raggio primitivo del pignone della pinza, mm

# Membri: nome, corpi, posizione dell'origine del sistema (sul suo asse di giunto), mm
LINKS = [
    ('base', ['Base', 'Base fondo', 'Servo J1'], (0, 0, 0)),
    ('torretta', ['Torretta J2', 'Servo J2 sx', 'Servo J2 dx'], (0, 0, 80)),
    ('braccio', ['Braccio', 'Servo J3'], (0, 0, 125)),
    ('avambraccio', ['Avambraccio', 'Servo J4'], (0, 0, 255)),
    ('polso_a', ['Polso A', 'Servo J5'], (76, 0, 255)),
    ('polso_b', ['Polso B', 'Servo J6'], (130, 0, 255)),
    ('utensile', ['Flangia', 'Pinza palmo', 'Pinza coperchio', 'Pinza pignone', 'Servo pinza'], (196, 0, 255)),
    ('dito_sx', ['Pinza dito sx'], (196, 0, 255)),
    ('dito_dx', ['Pinza dito dx'], (196, 0, 255)),
]
MESH = {'base': ['base', 'base_bottom'], 'torretta': ['turret_j2'], 'braccio': ['upper_arm'],
        'avambraccio': ['forearm'], 'polso_a': ['wrist_a'], 'polso_b': ['wrist_b'],
        'utensile': ['flange', 'gripper_palm', 'gripper_lid', 'gripper_pinion'],
        'dito_sx': ['gripper_finger_left'], 'dito_dx': ['gripper_finger_right']}
# giunto, padre, figlio, tipo, asse, limiti, coppia massima (N·m o N), velocità (rad/s o m/s)
JOINTS = [
    ('J1', 'base', 'torretta', 'revolute', (0, 0, 1), (-150, 150), STALL_NM, SPEED),
    ('J2', 'torretta', 'braccio', 'revolute', (0, 1, 0), (-100, 100), 2 * STALL_NM, SPEED),
    ('J3', 'braccio', 'avambraccio', 'revolute', (0, 1, 0), (-120, 45), STALL_NM, SPEED),
    ('J4', 'avambraccio', 'polso_a', 'revolute', (1, 0, 0), (-170, 170), STALL_NM, SPEED),
    ('J5', 'polso_a', 'polso_b', 'revolute', (0, 1, 0), (-95, 95), STALL_NM, SPEED),
    ('J6', 'polso_b', 'utensile', 'revolute', (1, 0, 0), (-170, 170), STALL_NM, SPEED),
    # dita: 0 = posa disegnata (aperte di 12 mm su 20 per dito); si chiudono di 12, si aprono di 8
    ('dito_sx', 'utensile', 'dito_sx', 'prismatic', (0, 1, 0), (-0.012, 0.008), STALL_NM / (RP / 1000) / 2, SPEED * RP / 1000),
    ('dito_dx', 'utensile', 'dito_dx', 'prismatic', (0, -1, 0), (-0.012, 0.008), STALL_NM / (RP / 1000) / 2, SPEED * RP / 1000),
]


def jacobi(a):
    a = [row[:] for row in a]
    for _ in range(60):
        p, q = max(((i, j) for i in range(3) for j in range(i + 1, 3)), key=lambda t: abs(a[t[0]][t[1]]))
        if abs(a[p][q]) < 1e-18:
            break
        th = 0.5 * math.atan2(2 * a[p][q], a[q][q] - a[p][p])
        c, s = math.cos(th), math.sin(th)
        for k in range(3):
            akp, akq = a[k][p], a[k][q]
            a[k][p], a[k][q] = c * akp - s * akq, s * akp + c * akq
        for k in range(3):
            apk, aqk = a[p][k], a[q][k]
            a[p][k], a[q][k] = c * apk - s * aqk, s * apk + c * aqk
    return sorted(a[i][i] for i in range(3))


def body_tensor(v, sign):
    """Tensore attorno al baricentro, assi del modello (kg cm2, con la massa calcolata da Fusion)."""
    m = v['massa_kg']
    cx, cy, cz = v['com_cm']
    ixx, iyy, izz, ixy, iyz, ixz = v['I_xyz']   # Fusion: attorno all'origine del modello
    return [[ixx - m * (cy * cy + cz * cz), sign * ixy + m * cx * cy, sign * ixz + m * cx * cz],
            [sign * ixy + m * cx * cy, iyy - m * (cx * cx + cz * cz), sign * iyz + m * cy * cz],
            [sign * ixz + m * cx * cz, sign * iyz + m * cy * cz, izz - m * (cx * cx + cy * cy)]]


# convenzione dei prodotti d'inerzia di Fusion: quella che ridà i suoi momenti principali
err = {}
for sign in (1, -1):
    err[sign] = sum(sum(abs(a - b) for a, b in zip(jacobi(body_tensor(v, sign)), sorted(v['I_princ'])))
                    / max(v['I_princ']) for v in bodies.values())
SIGN = min(err, key=err.get)
assert err[SIGN] < 1e-6, err


def scaled(name, fill):
    v = bodies[name]
    target = SERVO_KG if name.startswith('Servo') else v['vol_cm3'] * RHO_PETG * fill
    k = target / v['massa_kg']
    return target, [x * 10 for x in v['com_cm']], [[t * k * 1e-4 for t in row] for row in body_tensor(v, SIGN)]


def combine(names, fill):
    parts = [scaled(n, fill) for n in names]
    M = sum(p[0] for p in parts)
    C = [sum(p[0] * p[1][i] for p in parts) / M for i in range(3)]
    I = [[0.0] * 3 for _ in range(3)]
    for m, c, T in parts:
        d = [(c[i] - C[i]) / 1000 for i in range(3)]
        d2 = sum(x * x for x in d)
        for i in range(3):
            for j in range(3):
                I[i][j] += T[i][j] + m * ((d2 if i == j else 0) - d[i] * d[j])
    return M, C, I   # kg, mm (assi del modello), kg m2 attorno al baricentro


res = {name: {f: combine(parts, fv) for f, fv in FILL.items()} for name, parts, _ in LINKS}
origin = {name: o for name, _, o in LINKS}

# --- coppie statiche di gravità, caso peggiore ---
group = {n: i for i, (_, ps, _) in enumerate(LINKS) for n in ps}
group['Pinza dito sx'] = group['Pinza dito dx'] = 6
torque = {}
for f, fv in FILL.items():
    ms = {n: scaled(n, fv) for n in group}
    # J2: braccio e avambraccio in linea, tesi in orizzontale
    t2 = sum(m * ((c[2] - 125) if group[n] == 2 else 130 + c[0]) for n, (m, c, _) in ms.items() if group[n] >= 2)
    t2 += PAY * (130 + TCP[0])
    # J3 e J5: avambraccio orizzontale (posa di riposo)
    t3 = sum(m * c[0] for n, (m, c, _) in ms.items() if group[n] >= 3) + PAY * TCP[0]
    t5 = sum(m * (c[0] - 130) for n, (m, c, _) in ms.items() if group[n] >= 5) + PAY * (TCP[0] - 130)
    torque[f] = {k: v * G / 1000 for k, v in (('J2', t2), ('J3', t3), ('J5', t5))}
    torque[f]['massa_mobile_kg'] = sum(m for n, (m, c, _) in ms.items() if group[n] >= 1)

# --- rigidezza a flessione dei tratti più deboli in plastica: k = E·I/L ---
seg = {'braccio, colonna': ('Braccio', 'I_asse_y_mm4', (160, 210), 90),
       'avambraccio, due guance': ('Avambraccio', 'I_asse_y_mm4', (15, 30), 25),
       'polso B, due guance': ('Polso B', 'I_asse_y_mm4', (145, 150), 12)}
stiff = {}
for label, (body, key, rng, L) in seg.items():
    I = min(e[key] for e in sec[body] if rng[0] <= e['pos'] <= rng[1])
    stiff[label] = {'I_mm4': I, 'L_mm': L, 'k_Nm_rad': {str(E): E * I / L / 1000 for E in (1400, 2000)}}

json.dump({'links': {k: {f: {'massa_kg': v[0], 'baricentro_mm': v[1], 'I_baricentro_kgm2': v[2]}
                         for f, v in d.items()} for k, d in res.items()},
           'coppie_gravita_Nm': torque, 'rigidezze_plastica': stiff},
          open(os.path.join(QUI, 'dati', 'multibody.json'), 'w'), indent=1)

# --- URDF: posa zero = posa di riposo; tutti i sistemi paralleli agli assi del modello ---
def v3(p):
    return ' '.join('%.6g' % x for x in p)


lines = ['<?xml version="1.0"?>',
         '<!-- Kheiron, Orbinel Robotics. Generato da multibody/genera.py dal CAD in Fusion.',
         '     Posa zero = posa di riposo (braccio verticale, avambraccio orizzontale lungo x).',
         '     Masse e inerzie: stima nominale (pezzi stampati al 75 % pieni, servo 55 g da catalogo).',
         '     Attriti e smorzamenti NON misurati: valori a zero, da identificare sul robot. -->',
         '<robot name="kheiron">']
for name, _, o in LINKS:
    m, c, I = res[name]['nom']
    com = [(c[i] - o[i]) / 1000 for i in range(3)]
    vis = [-x / 1000 for x in o]
    lines.append('  <link name="%s">' % name)
    lines.append('    <inertial><origin xyz="%s" rpy="0 0 0"/><mass value="%.5f"/>' % (v3(com), m))
    lines.append('      <inertia ixx="%.4e" ixy="%.4e" ixz="%.4e" iyy="%.4e" iyz="%.4e" izz="%.4e"/></inertial>'
                 % (I[0][0], I[0][1], I[0][2], I[1][1], I[1][2], I[2][2]))
    for mesh in MESH[name]:
        geo = '<geometry><mesh filename="../stl/%s.stl" scale="0.001 0.001 0.001"/></geometry>' % mesh
        lines.append('    <visual><origin xyz="%s" rpy="0 0 0"/>%s</visual>' % (v3(vis), geo))
        lines.append('    <collision><origin xyz="%s" rpy="0 0 0"/>%s</collision>' % (v3(vis), geo))
    lines.append('  </link>')
for name, parent, child, kind, axis, lim, effort, vel in JOINTS:
    xyz = [(origin[child][i] - origin[parent][i]) / 1000 for i in range(3)]
    lo, hi = (math.radians(lim[0]), math.radians(lim[1])) if kind == 'revolute' else lim
    lines.append('  <joint name="%s" type="%s"><parent link="%s"/><child link="%s"/>' % (name, kind, parent, child))
    lines.append('    <origin xyz="%s" rpy="0 0 0"/><axis xyz="%s"/>' % (v3(xyz), v3(axis)))
    lines.append('    <limit lower="%.4f" upper="%.4f" effort="%.3f" velocity="%.3f"/>' % (lo, hi, effort, vel))
    if name == 'dito_dx':
        lines.append('    <mimic joint="dito_sx" multiplier="1" offset="0"/>')
    lines.append('    <dynamics damping="0" friction="0"/>  <!-- da misurare -->')
    lines.append('  </joint>')
tcp = [(TCP[i] - origin['utensile'][i]) / 1000 for i in range(3)]
lines += ['  <link name="tcp"/>',
          '  <joint name="tcp_fisso" type="fixed"><parent link="utensile"/><child link="tcp"/>',
          '    <origin xyz="%s" rpy="0 0 0"/></joint>' % v3(tcp), '</robot>', '']
open(os.path.join(QUI, 'kheiron.urdf'), 'w').write('\n'.join(lines))

for name in res:
    m, c, I = res[name]['nom']
    print(f"{name:12s} {m*1000:6.1f} g [{res[name]['min'][0]*1000:.0f}-{res[name]['max'][0]*1000:.0f}] "
          f"G {[round(x, 1) for x in c]} Ixx {I[0][0]*1e6:.1f} Iyy {I[1][1]*1e6:.1f} Izz {I[2][2]*1e6:.1f} "
          f"Ixy {I[0][1]*1e6:.1f} Ixz {I[0][2]*1e6:.1f} Iyz {I[1][2]*1e6:.1f} kg·mm2")
for f, t in torque.items():
    print(f, {k: round(v, 3) for k, v in t.items()})
for k, v in stiff.items():
    print(k, round(v['I_mm4']), 'mm4', v['L_mm'], 'mm', {e: round(x) for e, x in v['k_Nm_rad'].items()})
print('forza di presa teorica per dito a coppia di blocco: %.0f N' % (STALL_NM / (RP / 1000) / 2))
