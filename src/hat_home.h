/* Kung Lao puts his hat back after the lent fatality (src/lent_fatal.c). The hat goes along a path of its own around the body, over the shoulder to his back or from above onto his head,
   and the hand goes with it by the brim: a hat is round, so it is held wherever the hand is best. All of it is measured from the place where he wears it, which moves with him. */
enum { HAT_ON = 46, HAND_LEAVES = 50, HAND_DOWN = 78 };
static struct { Vec from, grip; float rim; int on; } goes_home;

static Vec at_bone(MkObj* o, int bone, Vec offset) { Vec v; get_bone_offset_world_pos(o, bone, &offset, &v); return v; }
static Vec as_offset(MkObj* o, int bone, Vec at) {
    const Vec zero = at_bone(o, bone, none), to = plus(at, zero, -1);
    return (Vec){dot(to, plus(at_bone(o, bone, (Vec){1, 0, 0}), zero, -1)), dot(to, plus(at_bone(o, bone, (Vec){0, 1, 0}), zero, -1)), dot(to, plus(at_bone(o, bone, (Vec){0, 0, 1}), zero, -1))};
}
/* the arm bends in the plane it is bent in, as the leg does in foot_stays */
static void hand_goes(MkObj* o, int side, Vec to, Vec points, float bends) {          /* `points`: where the elbow does, and `bends` how much */
    const int shoulder = side ? 17 : 15, elbow = 20 + side, wrist = 24 + side; Quat by; Vec a = joint(o, shoulder), m = joint(o, elbow), e = joint(o, wrist);
    const float one = size(plus(m, a, -1)), two = size(plus(e, m, -1)), far = fmaxf(fabsf(one - two) + 0.06f, fminf((one + two) * 0.99f, size(plus(to, a, -1))));
    Vec up = unit(plus(a, m, -1)), down = unit(plus(e, m, -1)), pin = cross(up, down); if (size(pin) < 1e-3f) return;
    const float is = acosf(fmaxf(-1, fminf(1, dot(up, down)))), wants = acosf(fmaxf(-1, fminf(1, (one * one + two * two - far * far) / (2 * one * two))));
    by = in_world(o, before(elbow)); *bone_turn(o, elbow) = even(after(undo(by), after(about(unit(pin), wants - is), after(by, *bone_turn(o, elbow))))); settle(o);
    e = joint(o, wrist); by = in_world(o, before(shoulder)); *bone_turn(o, shoulder) = even(after(undo(by), after(arc(plus(e, a, -1), plus(to, a, -1)), after(by, *bone_turn(o, shoulder))))); settle(o);
    a = joint(o, shoulder); const Vec along = unit(plus(joint(o, wrist), a, -1)); Vec is_at = plus(joint(o, elbow), a, -1), goal = points; is_at = plus(is_at, along, -dot(is_at, along)); goal = plus(goal, along, -dot(goal, along));
    if (size(is_at) < 0.01f || size(goal) < 0.01f) return;
    const float turn = atan2f(dot(along, cross(is_at, goal)), dot(is_at, goal)); by = in_world(o, before(shoulder)); *bone_turn(o, shoulder) = even(after(undo(by), after(about(along, bends * turn), after(by, *bone_turn(o, shoulder))))); settle(o);
}
static void hand_holds(MkObj* o, int side, Vec to, Vec points, float bends, float much) {       /* between the pose he has and that one, joint by joint: so the elbow cannot swing round */
    const int shoulder = side ? 17 : 15, elbow = 20 + side; const Quat was[] = {*bone_turn(o, shoulder), *bone_turn(o, elbow)};
    hand_goes(o, side, to, points, bends);
    *bone_turn(o, shoulder) = halfway(was[0], *bone_turn(o, shoulder), much); *bone_turn(o, elbow) = halfway(was[1], *bone_turn(o, elbow), much); settle(o);
}
/* t ticks after it began; 0 when all is done */
int hat_returns(PlyrPdata* me, MkObj* o, MkObj* hat, float t, int begins) {
    const int hand = get_bid_with_flip(o, HAND_R), side = hand == HAND_R; const int on_head = !strcmp(hat_place(me), "hat_head_desc");
    settle(o);       /* the joints are still where they were a tick ago */
    if (begins) {
        const Vec was = at_bone(hat, 0, none); goes_home.grip = plus(joint(o, hand), was, -1); goes_home.rim = size(goes_home.grip); goes_home.grip = unit(goes_home.grip);
        hat_to(me, hat, hat_place(me)); goes_home.from = was; goes_home.on = 0;
    }
    BoneMatcherState* m = (BoneMatcherState*)first_mkhdr(&hat->child_list); if (m == 0 || m->child_obj != hat || hat->weapon_definition == 0) return 0;
    const int worn = hat->weapon_definition->attachment_bone; const Vec rests = *(Vec*)&hat->weapon_definition->attachment_position, home = at_bone(o, worn, (Vec){o->flags.bit0A_6 ? -rests.x : rests.x, rests.y, rests.z});
    const Vec up = {0, 1, 0}; Vec out = plus(joint(o, side ? 17 : 15), joint(o, side ? 15 : 17), -1); out.y = 0; out = unit(out); Vec ahead = cross(out, up); if (dot(ahead, plus((Vec){sinf(o->ang.y), 0, cosf(o->ang.y)}, none, 0)) < 0) ahead = plus(none, ahead, -1);
    if (t < HAT_ON) {
        const float k = smooth(t / HAT_ON);
        const Vec over = on_head ? plus(plus(home, up, 0.38f), out, 0.10f) : plus(plus(plus(home, up, 0.30f), out, 0.42f), ahead, -0.16f);
        const Vec beside = plus(plus(mix(goes_home.from, over, 0.5f), up, on_head ? 0.12f : 0.20f), out, on_head ? 0.05f : 0.14f);
        Vec at; if (k < 0.33f) at = flow(goes_home.from, goes_home.from, beside, over, 1, 1, 1, k / 0.33f, 1, 0); else if (k < 0.70f) at = flow(goes_home.from, beside, over, home, 1, 1, 1, (k - 0.33f) / 0.37f, 0, 0); else at = flow(beside, over, home, home, 1, 1, 1, (k - 0.70f) / 0.30f, 0, 1);
        m->parent_offset = as_offset(o, worn, at); if (o->flags.bit0A_6) m->parent_offset.x *= -1;       /* that is turned round for who stands on the other side */
        m->blend_ticks = 0;
    } else m->parent_offset = rests;
    if (t > HAT_ON - 20 && !goes_home.on) { goes_home.on = 1; hair(o, on_head); }
    const float down = on_head ? HAND_DOWN : HAND_DOWN + 16;
    if (t < down) {
        const Vec mid = at_bone(hat, 0, none), axis = unit(plus(at_bone(hat, 0, up), mid, -1)), best = on_head ? plus(out, ahead, 0.35f) : plus(plus(none, up, 0.8f), out, 0.6f);
        /* round the brim, and only when the hat is near enough: at first it is held out at arm's length */
        const Vec was = unit(plus(goes_home.grip, axis, -dot(goes_home.grip, axis))), wants = unit(plus(best, axis, -dot(best, axis)));
        const Vec grip = turned(about(axis, smooth((t - 8) / 32) * atan2f(dot(axis, cross(was, wants)), dot(was, wants))), was);
        Vec to = plus(mid, grip, goes_home.rim), points = on_head ? plus(plus(out, up, -0.25f), ahead, 0.3f) : plus(plus(out, up, 0.7f), ahead, 0.5f); float leaves = HAND_LEAVES;
        /* from behind his shoulder the hand comes back the way it went and then down beside him: the shortest way would be through him */
        if (!on_head) {
            const Vec a = joint(o, side ? 17 : 15), beside = plus(plus(plus(a, out, 0.32f), up, 0.24f), ahead, 0.22f); const float k = smooth((t - HAND_LEAVES - 12) / 28); leaves += 24;
            to = mix(to, plus(mix(beside, joint(o, hand), k), out, 0.22f * sinf(3.14159f * k)), smooth((t - HAND_LEAVES) / 18)); points = mix(points, plus((Vec){0}, plus(joint(o, 20 + side), a, -1), 4), k);
        }
        hand_holds(o, side, to, points, smooth((t - 4) / 26), smooth(t / 5) * (1 - smooth((t - leaves) / (down - leaves))));
    }
    return t < down;
}
