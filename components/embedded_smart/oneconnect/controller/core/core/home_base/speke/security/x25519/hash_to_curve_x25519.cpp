/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "hash_to_curve_x25519.h"
#include "iotc_log.h"
#include "global_params.h"
#include "iotc_mpi.h"
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <string>

namespace OHOS {
namespace IotcManagement {

namespace {

// Curve25519 域参数: P = 2^255 - 19
constexpr const char* P_HEX =
    "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffed";

// Curve25519 上 sqrt(-1) mod P (RFC 9380 §J.1.1)
constexpr const char* SQRT_M1_DEC =
    "19681161376707505956807079304988542015446066515923890162744021073123829784752";

constexpr int32_t RADIX_HEX = 16;
constexpr int32_t RADIX_DEC = 10;
constexpr uint32_t L_BYTES = 48;     // ceil((255 + 128) / 8)
constexpr uint32_t OUT_BYTES = 32;   // Curve25519 点 x 坐标字节数

// === MPI 包装 =============================================================
struct ScopedMpi {
    IotcMpi v;

    ScopedMpi() = default;
    ~ScopedMpi() = default;
    ScopedMpi(const ScopedMpi&) = delete;
    ScopedMpi& operator=(const ScopedMpi&) = delete;
};

int32_t ReadString(ScopedMpi& out, int32_t radix, const char* s)
{
    return out.v.ReadString(radix, s);
}

int32_t Lset(ScopedMpi& out, int32_t value)
{
    return out.v.Lset(value);
}

int32_t Copy(ScopedMpi& dst, const ScopedMpi& src)
{
    return dst.v.Copy(src.v);
}

// 域操作 (mod p, 自动取正)
void ModPositive(const ScopedMpi& p, const ScopedMpi& src, ScopedMpi& out)
{
    out.v.Mod(&src.v, &p.v);
    if (out.v.CmpInt(0) < 0) {
        ScopedMpi tmp;
        tmp.v.Add(&out.v, &p.v);
        out.v.Copy(tmp.v);
    }
}

// (a + b) mod p
void AddMod(const ScopedMpi& a, const ScopedMpi& b, const ScopedMpi& p, ScopedMpi& out)
{
    out.v.Add(&a.v, &b.v);
    out.v.Mod(&out.v, &p.v);
}

// (a - b) mod p, 结果归一化到 [0, p)
void SubMod(const ScopedMpi& a, const ScopedMpi& b, const ScopedMpi& p, ScopedMpi& out)
{
    out.v.Sub(&a.v, &b.v);
    out.v.Mod(&out.v, &p.v);
    if (out.v.CmpInt(0) < 0) {
        ScopedMpi tmp;
        tmp.v.Add(&out.v, &p.v);
        out.v.Copy(tmp.v);
    }
}

// (a * b) mod p
void MulMod(const ScopedMpi& a, const ScopedMpi& b, const ScopedMpi& p, ScopedMpi& out)
{
    out.v.Mul(&a.v, &b.v);
    out.v.Mod(&out.v, &p.v);
}

// 模逆: inv0(0) = 0, 否则返回 x^(p-2) mod p
void InvMod(const ScopedMpi& x, const ScopedMpi& p, ScopedMpi& out)
{
    if (x.v.CmpInt(0) == 0) {
        Lset(out, 0);
        return;
    }
    ScopedMpi exp;
    ScopedMpi two;
    Lset(two, 2);
    exp.v.Sub(&p.v, &two.v);
    out.v.Exp(&x.v, &exp.v, &p.v);
}

// 通用幂
void PowMod(const ScopedMpi& base, const ScopedMpi& exp, const ScopedMpi& mod, ScopedMpi& out)
{
    out.v.Exp(&base.v, &exp.v, &mod.v);
}

// x 是否为平方剩余 (Euler 判别)
bool IsSquare(const ScopedMpi& x, const ScopedMpi& p)
{
    if (x.v.CmpInt(0) == 0) {
        return true;
    }
    ScopedMpi half;
    ScopedMpi one;
    ScopedMpi two;
    Lset(one, 1);
    Lset(two, 2);
    half.v.Sub(&p.v, &one.v);
    ScopedMpi exp;
    exp.v.Div(&half.v, &two.v, &exp.v, nullptr);  // quotient -> exp
    ScopedMpi result;
    PowMod(x, exp, p, result);
    return result.v.CmpInt(1) == 0;
}

// P ≡ 5 mod 8 优化的模平方根
void SqrtMod(const ScopedMpi& x, const ScopedMpi& p, const ScopedMpi& c1, ScopedMpi& out)
{
    if (x.v.CmpInt(0) == 0) {
        Lset(out, 0);
        return;
    }
    if (!IsSquare(x, p)) {
        Lset(out, 0);
        return;
    }
    ScopedMpi pPlus3;
    ScopedMpi three;
    Lset(three, 3);
    pPlus3.v.Add(&p.v, &three.v);
    ScopedMpi eight;
    ScopedMpi c2;
    Lset(eight, 8);
    c2.v.Div(&pPlus3.v, &eight.v, &c2.v, nullptr);  // quotient -> c2

    ScopedMpi tv1;
    PowMod(x, c2, p, tv1);
    ScopedMpi tv2;
    MulMod(tv1, c1, p, tv2);

    ScopedMpi tv1Sq;
    MulMod(tv1, tv1, p, tv1Sq);
    bool e = (tv1Sq.v.Cmp(&tv1Sq.v, &x.v) == 0);
    if (e) {
        Copy(out, tv1);
    } else {
        Copy(out, tv2);
    }
}

// 取 y 的最低位 (用于 sgn0 符号选择)
uint32_t Sgn0(ScopedMpi& y)
{
    std::vector<uint8_t> buf(OUT_BYTES, 0);
    y.v.ExportBinary(buf.data(), OUT_BYTES);
    return buf[OUT_BYTES - 1] & 0x01U;
}

/*
 * EC SPEKE 字节序约定：base.x 必须以 BE 字节返回（来自 mbedtls_mpi_write_binary，
 * 未做翻转），与本侧 ComputeSharedKey 接收 LE 线缆字节时走的 "SwapEndian +
 * read_binary(BE)" 链路在语义上对称，X25519 DH 对称性才能成立；若误改为 LE
 * 输出将导致 HMAC 校验失败。
 */
std::vector<uint8_t> MpiToBytes32Be(ScopedMpi& v)
{
    std::vector<uint8_t> buf(OUT_BYTES, 0);
    v.v.ExportBinary(buf.data(), OUT_BYTES);
    return buf;
}

// 取大端字节切片读取为 MPI
void BytesToMpi(const std::vector<uint8_t>& bytes, uint32_t offset, uint32_t len, ScopedMpi& out)
{
    if (offset + len > bytes.size()) {
        return;
    }
    out.v.ImportBinary(bytes.data() + offset, len);
}

// 椭圆曲线点
struct Point {
    ScopedMpi x;
    ScopedMpi y;
};

// map_to_curve (Elligator2 for Curve25519)
void MapToCurve(const ScopedMpi& u, const ScopedMpi& p, const ScopedMpi& j,
    const ScopedMpi& z, const ScopedMpi& c1, Point& out)
{
    ScopedMpi uSq;
    MulMod(u, u, p, uSq);
    ScopedMpi zUSq;
    MulMod(z, uSq, p, zUSq);
    ScopedMpi denom;
    ScopedMpi one;
    Lset(one, 1);
    AddMod(one, zUSq, p, denom);
    ScopedMpi invDenom;
    InvMod(denom, p, invDenom);
    ScopedMpi negJ;
    SubMod(p, j, p, negJ);
    ScopedMpi x1;
    MulMod(negJ, invDenom, p, x1);

    ScopedMpi x1Sq;
    MulMod(x1, x1, p, x1Sq);
    ScopedMpi x1Cube;
    MulMod(x1Sq, x1, p, x1Cube);
    ScopedMpi jx1Sq;
    MulMod(j, x1Sq, p, jx1Sq);
    ScopedMpi gx1;
    ScopedMpi tmp;
    AddMod(x1Cube, jx1Sq, p, tmp);
    AddMod(tmp, x1, p, gx1);

    ScopedMpi negX1;
    SubMod(p, x1, p, negX1);
    ScopedMpi x2;
    SubMod(negX1, j, p, x2);

    ScopedMpi x2Sq;
    MulMod(x2, x2, p, x2Sq);
    ScopedMpi x2Cube;
    MulMod(x2Sq, x2, p, x2Cube);
    ScopedMpi jx2Sq;
    MulMod(j, x2Sq, p, jx2Sq);
    ScopedMpi gx2;
    ScopedMpi tmp2;
    AddMod(x2Cube, jx2Sq, p, tmp2);
    AddMod(tmp2, x2, p, gx2);

    bool wantSgn1 = false;
    ScopedMpi chosenX;
    ScopedMpi chosenG;
    if (IsSquare(gx1, p)) {
        Copy(chosenX, x1);
        Copy(chosenG, gx1);
        wantSgn1 = true;
    } else {
        Copy(chosenX, x2);
        Copy(chosenG, gx2);
        wantSgn1 = false;
    }

    ScopedMpi y;
    SqrtMod(chosenG, p, c1, y);

    uint32_t sgn = Sgn0(y);
    bool needNeg = wantSgn1 ? (sgn != 1U) : (sgn != 0U);
    if (needNeg) {
        ScopedMpi negY;
        SubMod(p, y, p, negY);
        Copy(y, negY);
    }

    Copy(out.x, chosenX);
    Copy(out.y, y);
}

// 椭圆曲线点加
void ScalarAdd(const Point& a, const Point& b, const ScopedMpi& p, const ScopedMpi& j, Point& out)
{
    bool aIsZero = (a.x.v.CmpInt(0) == 0) && (a.y.v.CmpInt(0) == 0);
    bool bIsZero = (b.x.v.CmpInt(0) == 0) && (b.y.v.CmpInt(0) == 0);

    if (aIsZero) {
        Copy(out.x, b.x);
        Copy(out.y, b.y);
        return;
    }
    if (bIsZero) {
        Copy(out.x, a.x);
        Copy(out.y, a.y);
        return;
    }

    ScopedMpi m;
    if (a.x.v.Cmp(&a.x.v, &b.x.v) == 0) {
        ScopedMpi negB;
        SubMod(p, b.y, p, negB);
        if (a.y.v.Cmp(&a.y.v, &negB.v) == 0) {
            Lset(out.x, 0);
            Lset(out.y, 0);
            return;
        }
        // 切线斜率 (3x^2 + 2Jx + 1) / (2y)
        ScopedMpi three;
        ScopedMpi two;
        ScopedMpi one;
        Lset(three, 3);
        Lset(two, 2);
        Lset(one, 1);
        ScopedMpi xSq;
        MulMod(a.x, a.x, p, xSq);
        ScopedMpi term1;
        MulMod(three, xSq, p, term1);
        ScopedMpi jx;
        MulMod(j, a.x, p, jx);
        ScopedMpi term2;
        MulMod(two, jx, p, term2);
        ScopedMpi num;
        ScopedMpi tmp;
        AddMod(term1, term2, p, tmp);
        AddMod(tmp, one, p, num);
        ScopedMpi twoY;
        MulMod(two, a.y, p, twoY);
        ScopedMpi invDenom;
        InvMod(twoY, p, invDenom);
        MulMod(num, invDenom, p, m);
    } else {
        ScopedMpi num;
        ScopedMpi denom;
        SubMod(a.y, b.y, p, num);
        SubMod(a.x, b.x, p, denom);
        ScopedMpi invDenom;
        InvMod(denom, p, invDenom);
        MulMod(num, invDenom, p, m);
    }

    // x3 = m^2 - J - x1 - x2
    ScopedMpi mSq;
    MulMod(m, m, p, mSq);
    ScopedMpi tmp;
    SubMod(mSq, j, p, tmp);
    ScopedMpi tmp2;
    SubMod(tmp, a.x, p, tmp2);
    ScopedMpi x3;
    SubMod(tmp2, b.x, p, x3);

    ScopedMpi diff;
    SubMod(a.x, x3, p, diff);
    ScopedMpi y3Tmp;
    MulMod(m, diff, p, y3Tmp);
    ScopedMpi y3;
    SubMod(y3Tmp, a.y, p, y3);

    Copy(out.x, x3);
    Copy(out.y, y3);
}

} // namespace

std::vector<uint8_t> HashToCurveX25519::HashToPoint(const std::vector<uint8_t>& secret)
{
    if (secret.size() != GlobalParams::PAKE_SECRET_LENGTH_EC) {
        IOTC_LOGE("HashToCurveX25519::HashToPoint secret must be %{public}u bytes, got=%{public}zu",
            GlobalParams::PAKE_SECRET_LENGTH_EC, secret.size());
        return {};
    }

    ScopedMpi p;
    if (ReadString(p, RADIX_HEX, P_HEX) != 0) {
        IOTC_LOGE("HashToCurveX25519: read P failed");
        return {};
    }
    ScopedMpi j;
    ScopedMpi z;
    ScopedMpi c1;
    if (ReadString(j, RADIX_HEX, "76d06") != 0 ||  // 486662 (Montgomery A) as hex
        ReadString(z, RADIX_HEX, "2") != 0 ||
        ReadString(c1, RADIX_DEC, SQRT_M1_DEC) != 0) {
        IOTC_LOGE("HashToCurveX25519: read constants failed");
        return {};
    }

    ScopedMpi u0Bytes;
    ScopedMpi u1Bytes;
    BytesToMpi(secret, 0, L_BYTES, u0Bytes);
    BytesToMpi(secret, L_BYTES, L_BYTES, u1Bytes);

    ScopedMpi u0;
    ScopedMpi u1;
    ModPositive(p, u0Bytes, u0);
    ModPositive(p, u1Bytes, u1);

    Point q0 {};
    Point q1 {};
    MapToCurve(u0, p, j, z, c1, q0);
    MapToCurve(u1, p, j, z, c1, q1);

    Point sum {};
    ScalarAdd(q0, q1, p, j, sum);

    // clear_cofactor: ×8 via 3 doublings
    Point p2 {};
    Point p4 {};
    Point p8 {};
    ScalarAdd(sum, sum, p, j, p2);
    ScalarAdd(p2, p2, p, j, p4);
    ScalarAdd(p4, p4, p, j, p8);

    return MpiToBytes32Be(p8.x);
}

} // namespace IotcManagement
} // namespace OHOS