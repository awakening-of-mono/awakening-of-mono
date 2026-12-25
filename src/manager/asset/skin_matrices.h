#pragma once

#include <cmath>
#include <vector>
#include "../../kernel/math/quat.h"
#include "../../kernel/math/vec.h"
#include "skb_loader.h"

namespace manager {

// 3x4 skinning matrix (dormin layout: row-major with transposed access)
struct SkinMatrix {
    float m[12];  // [0-2]=row0+tx, [3-5]=row1+ty, [6-8]=row2+tz stored as dormin layout
};

namespace skin {

// Dormin qapply: rotate vector by quaternion with NEGATED scalar.
// q is in standard (x=I, y=J, z=K, w=S) format.
inline math::Vec3 qapply(math::Quat q, math::Vec3 v) {
    float a = -q.w;  // negate scalar (dormin convention)
    float b = q.x, c = q.y, d = q.z;
    float vx = v.x, vy = v.y, vz = v.z;

    float t2 = a * b, t3 = a * c, t4 = a * d;
    float t5 = -b * b, t6 = b * c, t7 = b * d;
    float t8 = -c * c, t9 = c * d, t10 = -d * d;

    return {2 * (t8 + t10) * vx + 2 * (t6 - t4) * vy + 2 * (t7 + t3) * vz + vx,
            2 * (t6 + t4) * vx + 2 * (t5 + t10) * vy + 2 * (t9 - t2) * vz + vy,
            2 * (t7 - t3) * vx + 2 * (t9 + t2) * vy + 2 * (t5 + t8) * vz + vz};
}

// Standard Hamilton product (same for both dormin and standard conventions)
inline math::Quat qcompose(math::Quat q1, math::Quat q2) {
    return q1 * q2;  // uses math::Quat::operator*
}

inline math::Quat qconjugate(math::Quat q) {
    return q.conjugate();
}

// Build dormin skinning matrix from quaternion + translation
inline SkinMatrix q2matrixt(math::Quat q, math::Vec3 trans) {
    // dormin uses (I,J,K,S) as (x,y,z,w) in the matrix formula
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float xw = x * w, yw = y * w, zw = z * w;

    SkinMatrix sm;
    sm.m[0] = 1 - 2 * (yy + zz);
    sm.m[1] = 2 * (xy - zw);
    sm.m[2] = 2 * (xz + yw);
    sm.m[3] = trans.x;
    sm.m[4] = 2 * (xy + zw);
    sm.m[5] = 1 - 2 * (xx + zz);
    sm.m[6] = 2 * (yz - xw);
    sm.m[7] = trans.y;
    sm.m[8] = 2 * (xz - yw);
    sm.m[9] = 2 * (yz + xw);
    sm.m[10] = 1 - 2 * (xx + yy);
    sm.m[11] = trans.z;
    return sm;
}

// Apply skinning matrix to vertex (dormin's transposed access pattern)
inline math::Vec3 mapply(const SkinMatrix& sm, math::Vec3 v) {
    float x = v.x, y = v.y, z = v.z;
    return {x * sm.m[0] + y * sm.m[4] + z * sm.m[8] + sm.m[3], x * sm.m[1] + y * sm.m[5] + z * sm.m[9] + sm.m[7],
            x * sm.m[2] + y * sm.m[6] + z * sm.m[10] + sm.m[11]};
}

// Forward kinematics using dormin convention
struct FKResult {
    std::vector<math::Quat> worldQ;
    std::vector<math::Vec3> worldV;
};

inline FKResult computeFK(const Skeleton& skel, const std::vector<math::Quat>* animRotations = nullptr) {
    size_t n = skel.bones.size();
    FKResult fk;
    fk.worldQ.resize(n);
    fk.worldV.resize(n);

    // Process in dependency order
    std::vector<bool> done(n, false);
    size_t remaining = n;
    while (remaining > 0) {
        bool progress = false;
        for (size_t i = 0; i < n; i++) {
            if (done[i])
                continue;
            const Bone& bone = skel.bones[i];
            math::Quat q = animRotations ? (*animRotations)[i] : bone.rotation;
            math::Vec3 t = bone.translation;
            int p = bone.parent;

            if (p < 0) {
                fk.worldV[i] = t;
                fk.worldQ[i] = q;
                done[i] = true;
                remaining--;
                progress = true;
            } else if (done[p]) {
                math::Vec3 rv = qapply(fk.worldQ[p], t);
                fk.worldV[i] = {rv.x + fk.worldV[p].x, rv.y + fk.worldV[p].y, rv.z + fk.worldV[p].z};
                fk.worldQ[i] = qcompose(q, fk.worldQ[p]);
                done[i] = true;
                remaining--;
                progress = true;
            }
        }
        if (!progress)
            break;
    }
    return fk;
}

// Compute per-bone skinning matrices (dormin's ml_skin_set_anim)
inline std::vector<SkinMatrix> computeSkinMatrices(const Skeleton& skel, const std::vector<math::Quat>& animRotations) {
    FKResult bind = computeFK(skel);
    FKResult anim = computeFK(skel, &animRotations);

    size_t n = skel.bones.size();
    std::vector<SkinMatrix> mats(n);

    for (size_t i = 0; i < n; i++) {
        math::Quat dq = qcompose(qconjugate(bind.worldQ[i]), anim.worldQ[i]);
        SkinMatrix tmpMat = q2matrixt(dq, {0, 0, 0});
        math::Vec3 rv = mapply(tmpMat, bind.worldV[i]);
        math::Vec3 dv = {anim.worldV[i].x - rv.x, anim.worldV[i].y - rv.y, anim.worldV[i].z - rv.z};
        mats[i] = q2matrixt(dq, dv);
    }

    return mats;
}

}  // namespace skin
}  // namespace manager
