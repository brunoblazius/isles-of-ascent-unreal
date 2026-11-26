"""Procedural blockout heightmap for Island 01.

Sea level is world Z = 0 with the landscape actor at Z = 0 and scale.z = 100,
so one heightmap unit is 100 / 128 cm. Coordinates below are in meters from the
landscape center: +X is the cliff side, -X the beach side.
"""
import math
import struct

SEA_LEVEL = 32768
UNITS_PER_METER = 128.0  # 100 cm / (100 / 128 cm)

COAST_RADIUS = 340.0       # mean distance from center to shoreline
COVE_ANGLE = math.radians(215)
COVE_DEPTH = 95.0          # how far the cove cuts into the coast
SEA_FLOOR = -14.0

HILLS = [  # (x, y, height, radius) in meters
    (0, 0, 8, 120),
    (-120, 150, 6, 80),
    (150, -100, 10, 90),
]


def coast_radius(theta):
    r = (COAST_RADIUS + 25 * math.sin(3 * theta + 1) + 15 * math.sin(5 * theta + 2)
         + 8 * math.sin(9 * theta))
    delta = math.atan2(math.sin(theta - COVE_ANGLE), math.cos(theta - COVE_ANGLE))
    return r - COVE_DEPTH * math.exp(-(delta / 0.12) ** 2)


def smoothstep(edge0, edge1, v):
    t = min(1.0, max(0.0, (v - edge0) / (edge1 - edge0)))
    return t * t * (3 - 2 * t)


def height_at(x, y):
    r = math.hypot(x, y)
    theta = math.atan2(y, x)
    c = math.cos(theta)
    cliff = max(0.0, c) ** 3
    beach = max(0.0, -c) ** 2
    d = r / coast_radius(theta)

    if d >= 1.0:
        return max(SEA_FLOOR, -(d - 1.0) * 60 * (1 + 3 * cliff))

    shore_width = 0.30 + 0.25 * beach - 0.27 * cliff
    t = min(1.0, (1.0 - d) / shore_width)
    s = t * t * (3 - 2 * t)
    # Plateau rises toward the cliff (+X) and drops toward the beach (-X).
    top = 28 + 45 * smoothstep(60, 240, x) - 10 * smoothstep(60, 240, -x)
    hills = sum(h * math.exp(-((x - hx) ** 2 + (y - hy) ** 2) / (hr * hr))
                for hx, hy, h, hr in HILLS)
    return s * (top + hills)


SAND_TOP = 0.3          # m: full sand at or below this height
SAND_FADE = 0.7         # m: sand fades to grass over this band
ROCK_SLOPE = 1.40       # rise/run where rock starts (~55 deg; boulder walls cover the rest)
ROCK_FADE = 0.20


# Dirt trails between the points of interest (meters). Each is a list of
# control points; the trail follows a Catmull-Rom curve through them.
TRAILS = [
    [(-230, 20), (-190, 60), (-130, 110), (-70, 160), (-20, 190)],       # spawn -> forest
    [(-20, 190), (40, 150), (90, 60), (140, -40), (170, -120), (181, -152)],  # forest -> quarry rim
    [(-230, 20), (-238, -40), (-232, -100), (-226, -134)],               # spawn -> cove shore
]
TRAIL_HALF_WIDTH = 1.6   # m
TRAIL_FADE = 1.2         # m of soft edge


def _catmull(p0, p1, p2, p3, t):
    t2, t3 = t * t, t * t * t
    return tuple(0.5 * (2 * b + (-a + c) * t + (2 * a - 5 * b + 4 * c - d) * t2 + (-a + 3 * b - 3 * c + d) * t3)
                 for a, b, c, d in zip(p0, p1, p2, p3))


def trail_points(spacing=1.0):
    """Dense points along every trail, about `spacing` meters apart."""
    pts = []
    for ctrl in TRAILS:
        c = [ctrl[0]] + ctrl + [ctrl[-1]]
        for i in range(len(c) - 3):
            seg = math.dist(c[i + 1], c[i + 2])
            n = max(2, int(seg / spacing))
            pts.extend(_catmull(c[i], c[i + 1], c[i + 2], c[i + 3], k / n) for k in range(n))
    return pts


def trail_distance_field(width, height, origin_x, origin_y):
    """Distance (m) from each heightmap vertex to the nearest trail, capped at 10 m."""
    cap = 10.0
    field = [[cap] * width for _ in range(height)]
    for px, py in trail_points(0.75):
        # Wobble the width a little along the trail so edges look trodden, not ruled.
        wob = 0.35 * math.sin(px * 0.21 + py * 0.17)
        i0, j0 = int(px - origin_x), int(py - origin_y)
        for j in range(max(0, j0 - 6), min(height, j0 + 7)):
            row = field[j]
            for i in range(max(0, i0 - 6), min(width, i0 + 7)):
                d = math.hypot(origin_x + i - px, origin_y + j - py) - wob
                if d < row[i]:
                    row[i] = d
    return field


def write_layer_weights(path_prefix, width, height, origin_x, origin_y):
    """Writes <prefix>_Grass/_Sand/_Rock/_Mud.r8 weight files (bytes summing to ~255 per vertex)."""
    h = [[height_at(origin_x + i, origin_y + j) for i in range(width)] for j in range(height)]
    trail = trail_distance_field(width, height, origin_x, origin_y)
    out = {'Grass': bytearray(), 'Sand': bytearray(), 'Rock': bytearray(), 'Mud': bytearray()}
    for j in range(height):
        row = h[j]
        up = h[max(0, j - 1)]
        dn = h[min(height - 1, j + 1)]
        for i in range(width):
            dx = (row[min(width - 1, i + 1)] - row[max(0, i - 1)]) / 2.0
            dy = (dn[i] - up[i]) / 2.0
            slope = (dx * dx + dy * dy) ** 0.5
            rock = smoothstep(ROCK_SLOPE, ROCK_SLOPE + ROCK_FADE, slope)
            mud = (1.0 - smoothstep(TRAIL_HALF_WIDTH, TRAIL_HALF_WIDTH + TRAIL_FADE, trail[j][i])) * (1.0 - rock)
            sand = (1.0 - smoothstep(SAND_TOP, SAND_TOP + SAND_FADE, row[i])) * (1.0 - rock - mud)
            r, m, s = round(rock * 255), round(mud * 255), round(sand * 255)
            out['Rock'].append(r)
            out['Mud'].append(m)
            out['Sand'].append(s)
            out['Grass'].append(max(0, 255 - r - m - s))
    paths = {}
    for name, data in out.items():
        paths[name] = f'{path_prefix}_{name}.r8'
        with open(paths[name], 'wb') as f:
            f.write(bytes(data))
    return paths


def write_r16(file_path, width, height, origin_x, origin_y):
    """Writes the island as .r16; origin is the world position (m) of vertex 0."""
    values = []
    for j in range(height):
        y = origin_y + j
        for i in range(width):
            h = SEA_LEVEL + height_at(origin_x + i, y) * UNITS_PER_METER
            values.append(max(0, min(65535, round(h))))
    with open(file_path, 'wb') as f:
        f.write(struct.pack(f'<{len(values)}H', *values))
