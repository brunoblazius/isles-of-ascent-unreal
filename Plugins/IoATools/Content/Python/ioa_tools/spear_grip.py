"""Bakes the two-handed spear carry into the locomotion animations (A_LancaPose_*, A_LancaCorrida_*).

See Docs/Lanca_Pegada.md for the why and the step-by-step. In short, inside a test-mode PIE with the spear
equipped (IoA.AutoPlay 1, IoA.TestSaves 1 set before Play):

    exec(open(r'<this file>').read(), ns := {})
    K = builtins.grip_ik
    K['P'].update(Gr=..., D=..., spacing=...)   # where the hands go (mannequin component space)
    K['calibrate'](); K['bake'](K['MM'], 'A_LancaPose_Idle'); K['calibrate']()   # twice: pose-dependent
    K['bake_all']()                                # 20 animations; strafes may need ns['TORSO_FOLLOW'] up to 1.0
    rel = K['carry_offset'](12.0)                  # -> DA_Item_Lanca_Pedra.CarryHoldOffset
"""
import unreal, math, builtins
ML = unreal.MathLibrary
AL = unreal.AnimationLibrary
V = unreal.Vector
SP = ['spine_05', 'spine_04', 'spine_03', 'spine_02', 'spine_01', 'pelvis', 'root']
UNARMED = '/Game/Characters/Mannequins/Anims/Unarmed/'
OUTDIR = '/Game/IoA/Animations/Lanca/Corrida'


def chain(b):
    s = b[-1]
    if b.startswith('hand'):
        return [b, 'lowerarm_' + s, 'upperarm_' + s, 'clavicle_' + s] + SP
    if b.startswith('clavicle'):
        return [b] + SP
    return SP[SP.index(b):]


def cs(a, b, t):
    T = unreal.Transform()
    for x in chain(b):
        T = ML.compose_transforms(T, AL.get_bone_pose_for_time(a, x, t, False))
    return T


def C(a, b): return ML.compose_transforms(a, b)
def inv(T): return ML.invert_transform(T)
def nrm(v): return v * (1.0 / max(v.length(), 1e-6))


def between(u, v):
    ax = u.cross(v); s = ax.length(); c = u.dot(v)
    if s < 1e-6:
        return unreal.Quat()
    return ML.rotator_from_axis_and_angle(ax * (1 / s), math.degrees(math.atan2(s, c))).quaternion()


def setrot(T, q): return unreal.Transform(T.translation, q.rotator(), T.scale3d)


MM = unreal.load_asset(UNARMED + 'MM_Idle')
REFT = cs(MM, 'spine_02', 0)
P = {'Gr': V(-20, 10, 96), 'D': nrm(V(0.85, 0.52, 0.06)), 'spacing': 36.0,
     'pole_r': V(-30, -20, -10), 'pole_l': V(35, -25, -20)}
G = {}  # side -> (grip centre, grip axis) in the mannequin hand's frame


def arm(S, E0, U0, Ll, Lh, T, pole, A, B):
    dv = T - S; dd = min(dv.length(), A + B - 0.3); dirST = nrm(dv)
    along = (A * A - B * B + dd * dd) / (2 * dd); h = math.sqrt(max(A * A - along * along, 0))
    pv = pole - S; perp = nrm(pv - dirST * pv.dot(dirST))
    E = S + dirST * along + perp * h; Tc = S + dirST * dd
    Un = setrot(U0, between(nrm(E0 - S), nrm(E - S)) * U0.rotation)
    Lw2 = C(Ll, Un); H2 = C(Lh, Lw2)
    Ln = setrot(Lw2, between(nrm(H2.translation - Lw2.translation), nrm(Tc - E)) * Lw2.rotation)
    return Un, Ln


TORSO_FOLLOW = 0.3  # how much of the lower spine's turn the spear follows (strafes twist the hips a lot)


def torso_frame(a, t):
    M = C(inv(REFT), cs(a, 'spine_02', t))
    ang = M.rotation.get_angle()
    if ang < 1e-5:
        q = unreal.Quat()
    else:
        q = ML.rotator_from_axis_and_angle(M.rotation.get_rotation_axis(), math.degrees(ang) * TORSO_FOLLOW).quaternion()
    return unreal.Transform(M.translation, q.rotator(), V(1, 1, 1))


def solve_base(a, t, Gr_local=None):
    M = torso_frame(a, t)
    D = nrm(ML.transform_direction(M, P['D']))
    Gr = ML.transform_location(M, Gr_local if Gr_local is not None else P['Gr'])
    tgt = {'r': Gr, 'l': Gr + D * P['spacing']}
    loc = {}
    for s in 'rl':
        Cl, Al = G[s]
        Lu = AL.get_bone_pose_for_time(a, 'upperarm_' + s, t, False)
        Ll = AL.get_bone_pose_for_time(a, 'lowerarm_' + s, t, False)
        Lh = AL.get_bone_pose_for_time(a, 'hand_' + s, t, False)
        Cw = cs(a, 'clavicle_' + s, t); U0 = C(Lu, Cw); S = U0.translation
        E0 = C(Ll, U0).translation; H0 = C(Lh, C(Ll, U0)).translation
        A = (E0 - S).length(); B = (H0 - E0).length()
        pole = S + ML.transform_direction(M, P['pole_' + s])
        R = C(Lh, C(Ll, U0)).rotation
        for _ in range(12):
            Un, Ln = arm(S, E0, U0, Ll, Lh, tgt[s] - R.rotate_vector(Cl), pole, A, B)
            Rnat = C(Lh, Ln).rotation
            R = between(nrm(Rnat.rotate_vector(Al)), D) * Rnat
        Hn = unreal.Transform(C(Lh, Ln).translation, R.rotator(), Lh.scale3d)
        loc['upperarm_' + s] = C(Un, inv(Cw)); loc['lowerarm_' + s] = C(Ln, inv(Un)); loc['hand_' + s] = C(Hn, inv(Ln))
        loc['_err_' + s] = (ML.transform_location(Hn, Cl) - tgt[s]).length()
        loc['_tgt_' + s] = tgt[s]
    return loc


def grip_pos(a, t, loc, s):
    Cw = cs(a, 'clavicle_' + s, t)
    H = C(loc['hand_' + s], C(loc['lowerarm_' + s], C(loc['upperarm_' + s], Cw)))
    return ML.transform_location(H, G[s][0])


def solve(a, t):
    """Like solve_base, but slides the whole spear line toward a hand that cannot reach (keeps both on the line)."""
    M = torso_frame(a, t)
    shift = V(0, 0, 0); best = None
    for _ in range(6):
        loc = solve_base(a, t, P['Gr'] + ML.inverse_transform_direction(M, shift))
        e = max(loc['_err_r'], loc['_err_l'])
        if best is None or e < best[0]:
            best = (e, loc)
        if e < 0.3:
            break
        s = 'r' if loc['_err_r'] >= loc['_err_l'] else 'l'
        shift = shift + (grip_pos(a, t, loc, s) - loc['_tgt_' + s]) * 1.05
    return best[1]


def bake(src, name):
    seq = unreal.load_asset(OUTDIR + '/' + name) or unreal.AssetToolsHelpers.get_asset_tools().duplicate_asset(name, OUTDIR, src)
    L = src.get_play_length(); nk = AL.get_num_keys(seq)
    keys = {}; err = 0
    names = [str(n) for n in AL.get_animation_track_names(src)]
    for k in range(nk):
        t = min(L * k / max(nk - 1, 1), L - 1e-4)
        # The whole body from the source (older copies drifted at the clavicles); the arms come from the solver.
        sol = solve(src, t)
        for b in names:
            if b not in sol:
                sol[b] = AL.get_bone_pose_for_time(src, b, t, False)
        for b, T in sol.items():
            if b.startswith('_'):
                if b.startswith('_err'):
                    err = max(err, T)
                continue
            keys.setdefault(b, ([], [], []))
            keys[b][0].append(T.translation); keys[b][1].append(T.rotation); keys[b][2].append(T.scale3d)
    c = seq.get_editor_property('controller'); c.open_bracket(unreal.Text('ik grip'))
    for b, (p, r, s) in keys.items():
        c.set_bone_track_keys(b, p, r, s)
    c.close_bracket(); unreal.EditorAssetLibrary.save_loaded_asset(seq)
    return round(err, 1)


JOBS = [('MM_Idle', 'A_LancaPose_Idle'), ('Jump/MM_Jump', 'A_LancaPose_Jump'),
        ('Jump/MM_Fall_Loop', 'A_LancaPose_Fall'), ('Jump/MM_Land', 'A_LancaPose_Land')]
for g in ['Walk', 'Jog']:
    for d in ['Fwd', 'Fwd_Left', 'Fwd_Right', 'Left', 'Right', 'Bwd', 'Bwd_Left', 'Bwd_Right']:
        JOBS.append(('%s/MF_Unarmed_%s_%s' % (g, g, d), 'A_LancaCorrida_%s_%s' % (g, d)))


def bake_all():
    return [(n, bake(unreal.load_asset(UNARMED + s), n)) for s, n in JOBS]


# ---- live PIE helpers ----
def pie():
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    pawn = unreal.GameplayStatics.get_player_controller(w, 0).get_controlled_pawn()
    if pawn is None:  # the debug camera has taken the controller: the player is the only character with an inventory
        pawn = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character)
                if a.get_component_by_class(unreal.IoAInventoryComponent)][0]
    body = [c for c in pawn.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name() == 'StylizedMesh'][0]
    held = [c for c in pawn.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'HeldTool'][0]
    return w, pawn, pawn.get_editor_property('mesh'), body, held


def circ(a, b, c):
    ab = b - a; ac = c - a; n = ab.cross(ac); nn = n.dot(n)
    return a + ((n.cross(ab)) * ac.dot(ac) + (ac.cross(n)) * ab.dot(ab)) * (1.0 / (2 * nn)), nrm(n)


def body_grip(body, s):
    """World grip centre and axis (pinky->index side) of the visible hand's curled fingers."""
    c = V(0, 0, 0); ax = V(0, 0, 0)
    side = body.get_socket_location('index_01_' + s) - body.get_socket_location('pinky_01_' + s)
    for f in ['index', 'middle', 'ring', 'pinky']:
        cc, nv = circ(*[body.get_socket_location('%s_%s_%s' % (f, j, s)) for j in ['01', '02', '03']])
        if nv.dot(side) < 0:
            nv = nv * -1
        c = c + cc; ax = ax + nv
    return c * 0.25, nrm(ax)


def calibrate():
    _, _, mesh, body, _ = pie()
    for s in 'rl':
        H = mesh.get_socket_transform('hand_' + s, unreal.RelativeTransformSpace.RTS_WORLD)
        c, ax = body_grip(body, s)
        G[s] = (ML.inverse_transform_location(H, c), ML.inverse_transform_direction(H, ax))
    return {s: [round(x, 1) for x in (G[s][0].x, G[s][0].y, G[s][0].z)] for s in G}


def body_grips_local():
    _, _, mesh, body, _ = pie()
    CT = mesh.get_world_transform()
    return [ML.inverse_transform_location(CT, body_grip(body, s)[0]) for s in 'rl']


def carry_offset(butt_gap=12.0):
    """HoldOffset on the visible hand_r: shaft through both visible grips, rear hand butt_gap cm from the butt."""
    _, _, mesh, body, held = pie()
    r = body_grip(body, 'r')[0]; l = body_grip(body, 'l')[0]
    dn = nrm(l - r)
    T = held.get_world_transform(); bb = held.static_mesh.get_bounding_box(); sc = T.scale3d
    dc = nrm(ML.transform_direction(T, V(0, 0, 1)))
    q = between(dc, dn) * T.rotation
    lp = V((bb.min.x + bb.max.x) / 2, (bb.min.y + bb.max.y) / 2, bb.min.z + butt_gap / sc.z)
    t = r - q.rotate_vector(V(lp.x * sc.x, lp.y * sc.y, lp.z * sc.z))
    W = unreal.Transform(t, q.rotator(), sc)
    H = body.get_socket_transform('hand_r', unreal.RelativeTransformSpace.RTS_WORLD)
    return ML.make_relative_transform(W, H)


def look(fwd=90.0, right=20.0, up=10.0, target_bone='hand_r'):
    w, pawn, _, body, _ = pie()
    dc = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.DebugCameraController)
    if not dc:
        unreal.SystemLibrary.execute_console_command(w, 'ToggleDebugCamera', unreal.GameplayStatics.get_player_controller(w, 0))
        dc = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.DebugCameraController)
        unreal.SystemLibrary.execute_console_command(w, 'fov 30', dc[0])
    sp = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.SpectatorPawn)[0]
    tgt = body.get_socket_location(target_bone)
    f = pawn.get_actor_forward_vector(); r = pawn.get_actor_right_vector()
    eye = tgt + f * fwd + r * right + V(0, 0, up)
    sp.set_actor_location(eye, False, True)
    dc[0].set_control_rotation(ML.find_look_at_rotation(eye, tgt))


builtins.grip_ik = dict(P=P, G=G, solve=solve, solve_base=solve_base, bake=bake, bake_all=bake_all, calibrate=calibrate,
                        body_grips_local=body_grips_local, carry_offset=carry_offset, look=look, pie=pie, MM=MM)
