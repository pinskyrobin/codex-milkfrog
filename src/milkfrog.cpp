#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
using namespace std;
using F = double;
// 模型坐标中，x 向右，y 向下，z 朝向观察者。颜色按 RGB 0–255 取值。
enum Pose { Snack, Play, Sleep, Type, Wave, Celebrate, Travel };
struct Track {
    Pose pose;
    array<int, 4> phase;
};
// Codex V3 的行顺序固定。phase 取自长度为 25 的动作周期。
// 移动和视线由列号直接控制，下面的采样时刻只控制基础姿势。
constexpr Track tracks[] = {
    {Snack, {0, 7, 12, 18}}, // 0 待机吃饼干
    {Travel, {}},            // 1 向右
    {Travel, {}},            // 2 向左
    {Wave, {0, 2, 4, 6}},    // 3 挥手
    {Travel, {}},            // 4 跳跃
    {Type, {0, 6, 12, 18}},  // 5 受挫
    {Type, {}},              // 6 等待输入
    {Type, {2, 5, 8, 11}},   // 7 敲键盘
    {Type, {0, 6, 12, 18}},  // 8 检查结果
    {Snack, {}},
    {Snack, {}}, // 9、10 视线
    {Travel, {}},
    {Travel, {}}, // 11、12 上、下
    {Travel, {}},
    {Travel, {}}, // 13、14 右上、左上
    {Travel, {}},
    {Travel, {}}, // 15、16 右下、左下
};
static_assert(size(tracks) == 17);

const F pi = 3.14159265358979323846, tau = 2 * pi;
F sat(F t) {
    return clamp(t, 0., 1.);
}
F smooth(F a, F b, F x) {
    F t = sat((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
F sq(F a) {
    return a * a;
}
struct V {
    F x = 0, y = 0, z = 0;
    V operator+(V a) const { return {x + a.x, y + a.y, z + a.z}; }
    V operator-(V a) const { return {x - a.x, y - a.y, z - a.z}; }
    V operator*(F k) const { return {x * k, y * k, z * k}; }
    V operator*(V a) const { return {x * a.x, y * a.y, z * a.z}; }
    F dot(V a) const { return x * a.x + y * a.y + z * a.z; }
    V cross(V a) const { return {y * a.z - z * a.y, z * a.x - x * a.z, x * a.y - y * a.x}; }
    V unit() const { return *this * (1. / sqrt(1e-20 + dot(*this))); }
    V rz(F r) const { return {x * cos(r) - y * sin(r), x * sin(r) + y * cos(r), z}; }
    V ry(F r) const { return {x * cos(r) + z * sin(r), y, z * cos(r) - x * sin(r)}; }
    V rx(F r) const { return {x, y * cos(r) - z * sin(r), z * cos(r) + y * sin(r)}; }
};
template <class T> T mix(T a, T b, F t) {
    return a + (b - a) * t;
}
template <class T> T bez(T a, T b, T c, T d, F t) {
    F s = 1 - t;
    return a * (s * s * s) + b * (3 * s * s * t) + c * (3 * s * t * t) + d * (t * t * t);
}
// 主色、肚皮、掌心、眼睛和睡帽。
const V yellow{255, 196, 47}, white{255, 239, 201}, tummy{255, 214, 165}, brown{126, 82, 43},
    lime{179, 202, 91}, ink{26, 19, 13}, lip{96, 42, 12}, pink{255, 149, 159},
    hatBand{255, 173, 180}, frost{255, 194, 194};
struct Vertex {
    V p, c;
};
const int S = 2, N = 360 * S;
struct Pix {
    float z = -1500, r = 0, g = 0, b = 0;
    int mat = 0;
};
struct Render {
    vector<Pix> pix = vector<Pix>(N * N);
    int row, col;
    bool moving = false;
    F viewAngle = 0, stride = 0, hop = 0;
    Pose state;
    int idx;
    F t, scale = 1, sx = 1, sy = 1, x0 = 180, y0 = 320, rotation = 0;
    F yaw = 0, tilt = 0, nod = 0, side = 0, blink = 1, look = 0, smile = 1, looky = 0;
    int mat = 0;
    V footOrigin, footDirection;
    V footPigment(V p) {
        F z = (p - footOrigin).dot(footDirection);
        return mix(yellow, brown, smooth(-36., -4., z));
    }
    V map(V p) {
        return V{x0, y0, 0} + (V{p.x * sx, (p.y - 320) * sy, p.z}.ry(viewAngle).rz(rotation)) * scale;
    }
    void tri(Vertex a, Vertex b, Vertex c) {
        V w = b.p - a.p, u = c.p - a.p;
        F det = w.x * u.y - u.x * w.y;
        if (abs(det) < 1e-9)
            return;
        int x1 = max(0, (int)ceil(min({a.p.x, b.p.x, c.p.x}))),
            x2 = min(N - 1, (int)floor(max({a.p.x, b.p.x, c.p.x})));
        int y1 = max(0, (int)ceil(min({a.p.y, b.p.y, c.p.y}))),
            y2 = min(N - 1, (int)floor(max({a.p.y, b.p.y, c.p.y})));
        F inv = 1. / det;
        for (int y = y1; y <= y2; y++) {
            Pix *line = &pix[y * N];
            F dy = y - a.p.y;
            for (int x = x1; x <= x2; x++) {
                F dx = x - a.p.x;
                F m = (dx * u.y - dy * u.x) * inv, n = (dy * w.x - dx * w.y) * inv;
                if (m < -1e-7 || n < -1e-7 || m + n > 1.0000001)
                    continue;
                F z = a.p.z + m * w.z + n * u.z;
                if (z <= line[x].z)
                    continue;
                V col = a.c + (b.c - a.c) * m + (c.c - a.c) * n;
                line[x] = {(float)z, (float)col.x, (float)col.y, (float)col.z, mat};
            }
        }
    }
    template <class FN> void mesh(int m, int n, FN fn) {
        vector<Vertex> last(m + 1), row(m + 1);
        for (int j = 0; j <= n; j++) {
            for (int i = 0; i <= m; i++) {
                Vertex v = fn(F(i) / m, F(j) / n);
                if (mat == 7)
                    v.c = footPigment(v.p);
                v.p = map(v.p) * S;
                row[i] = v;
                if (i && j) {
                    tri(last[i - 1], last[i], row[i - 1]);
                    tri(last[i], row[i], row[i - 1]);
                }
            }
            swap(last, row);
        }
    }
    void ball(V center, V rad, V c, F rot = 0, F turn = 0, F pitch = 0) {
        int res = clamp((int)(max({rad.x, rad.y, rad.z}) * 2.3), 24, 104);
        mesh(res, res / 2, [&](F u, F v) {
            F a = tau * u, b = pi * (v - .5);
            V p = V{sin(a) * cos(b), sin(b), cos(a) * cos(b)} * rad;
            return Vertex{center + p.rx(pitch).ry(turn).rz(rot), c};
        });
    }
    void orb(V p, F r, V c) { ball(p, {r, r, r}, c); }
    template <class FC>
    void tube(V a, V b, V c, V d, F r0, F r1, FC color, int res = 32, bool ends = true) {
        V tangent = (d - a).unit(), axis = abs(tangent.z) < .85 ? V{0, 0, 1} : V{0, 1, 0};
        mesh(res, res * 2, [&](F u, F v) {
            V h = ((b - a) * sq(1 - v) + (c - b) * (2 * v * (1 - v)) + (d - c) * sq(v)).unit();
            V l = h.cross(axis).unit(), w = h.cross(l);
            V pos = bez(a, b, c, d, v) + (l * cos(tau * u) + w * sin(tau * u)) * mix(r0, r1, v);
            return Vertex{pos, color(v)};
        });
        if (ends) {
            orb(a, r0, color(0));
            orb(d, r1, color(1));
        }
    }
    void line(V a, V b, F r, V c) {
        tube(a, mix(a, b, .333), mix(a, b, .666), b, r, r, [&](F) { return c; }, 12);
    }
    void curve(V a, V b, V c, V d, F r, V col) {
        tube(a, b, c, d, r, r, [&](F) { return col; }, 16);
    }
    void box(V a, V b, V c, V d, F r, V col) {
        mesh(3, 3, [&](F u, F v) { return Vertex{mix(mix(a, b, u), mix(d, c, u), v), col}; });
        line(a, b, r, col);
        line(b, c, r, col);
        line(c, d, r, col);
        line(d, a, r, col);
    }
    F radius(F y) {
        if (y < 110)
            return 66 * sqrt(max(0., 1. - sq((110 - y) / 65)));
        if (y < 253) {
            F h = (y - 110) / 143;
            return 66 + 39 * (h * h * (3 - 2 * h));
        }
        return 105 * sqrt(max(0., 1. - sq((y - 253) / 60)));
    }
    V head(V p) {
        F h = 1 - smooth(135, 222, p.y);
        V v = p - V{0, 112, 0};
        v = v.rx(nod * h).rz(tilt * h);
        return v + V{side * h, 112, 0};
    }
    V top(F a, F y, F extra = 0) {
        F r = radius(y), z = .93 * r;
        F lift =
            7 * exp(-sq((y - 123) / 32)) - 3 * exp(-sq((y - 170) / 18)) + 6 * exp(-sq((y - 245) / 45));
        return head(V{r * sin(a), y, z * cos(a) + lift * sq(max(0., cos(a)))}.ry(
                        yaw * (1 - .27 * smooth(150, 230, y))) +
                    V{sin(a + yaw) * extra, 0, cos(a + yaw) * extra});
    }
    void base() {
        mesh(192, 192, [&](F u, F v) {
            F a = (u - .5) * tau, y = 45 + 268 * (.5 - .5 * cos(pi * v)), radius_here = radius(y);
            F ellipse = sq(radius_here * sin(a) / 77.) + sq((y - 241.) / 62.);
            V col = mix(yellow, tummy, cos(a) > 0 ? smooth(1.04, .96, ellipse) : 0.);
            return Vertex{top(a, y), col};
        });
        for (int s : {-1, 1}) {
            F angle = .605 * s, ey = 99;
            V center = top(angle, ey, -4.5);
            F view = yaw + angle;
            F size = state == Wave ? 18.6 : 17.8;
            mat = 1;
            ball(center, {size + 1, size + 1, 9}, lime, tilt, view, .175 + nod);
            auto eye = [&](F x, F y, F z) {
                return center + V{x, y, z}.rx(.175 + nod).ry(view).rz(tilt);
            };
            if (blink < .20) {
                V k = eye(-10, 2, 8.6), e = eye(10, 2, 8.6);
                F yy = state == Sleep ? 8 : -5;
                curve(k, eye(-5, yy, 11), eye(5, yy, 11), e, 1.78, ink);
            } else {
                F dx = look - 1.85 * s, dy = looky + 1.25,
                  sz = (state == Wave || state == Snack) ? 10.25 : 9.7;
                mat = 2;
                ball(eye(dx, dy, 7.6), {sz, sz * blink, 3.4 * blink}, V{20, 17, 14}, tilt, view,
                     .175 + nod);
                if (blink > .52) {
                    mat = 4;
                    orb(eye(dx - 2.7, dy - 2.55 * blink, 7.6 + 3.18 * blink),
                        state == Snack ? 1.7 : 1.14, V{237, 230, 208});
                }
            }
            mat = 0;
        }

        mat = 3;
        mesh(60, 16, [&](F u, F v) {
            F f = (u - .5) * 2;
            F h = 1.18 * sqrt(max(0., 1. - pow(f, 6)));
            return Vertex{top(f * .288, 124 - .9 * smile + (1 - f * f) * 3.65 * smile + h * cos(v * tau),
                              0.49 + h * sin(v * tau)),
                          lip};
        });
        mat = 0;
    }
    // Apply a smooth union to the actual 3D volumes at the root of each limb.
    // The original, unblended forearm and fingertips keep their full silhouettes.
    struct Segment {
        V p, u;
        F len, rad, dr;
        F nearest(V q, F &ratio) const {
            V v = q - p;
            F t = sat(v.dot(u) / len);
            V d = v - u * (t * len);
            ratio = t;
            return sqrt(d.dot(d)) - rad - dr * t;
        }
    };
    F torso(V p) const {
        // Invert the neck pose. The torso below the neck is stationary.
        V u = p;
        if (p.y < 224) {
            for (int j = 0; j < 4; j++) {
                F a = 1 - smooth(135, 222, u.y);
                u = (p - V{side * a, 112, 0}).rz(-tilt * a).rx(-nod * a) + V{0, 112, 0};
            }
        }
        F a = yaw * (1 - .27 * smooth(150, 230, u.y));
        u = u.ry(-a);
        F lift = 7 * exp(-sq((u.y - 123) / 32)) - 3 * exp(-sq((u.y - 170) / 18)) +
                 6 * exp(-sq((u.y - 245) / 45));
        F cs = max(0., u.z) / .93;
        F z = cs;
        for (int k = 0; k < 3; k++)
            z = (u.z - lift * z * z / (u.x * u.x + z * z + 1e-6)) / .93;
        F radial = sqrt(sq(u.x) + z * z);
        if (u.y > 253) {
            F k = (u.y - 253) * 1.75;
            F a = sqrt(radial * radial + k * k);
            return (a - 105) * a / sqrt(radial * radial + 3.0625 * k * k + 1e-8);
        }
        F t = sat((u.y - 110) / 143);
        return radial - 66 - 39 * t * t * (3 - 2 * t);
    }
    void join(V a, V b, V c, V d, F r0, F r1, bool leg) {
        constexpr int M = 13;
        Segment pieces[M];
        const F tEnd = leg ? .97 : .92;
        F strength = leg ? 36. : 44.;
        V prev = a;
        F xlo = N, ylo = N, xhi = 0, yhi = 0, zmax = 0;
        for (int j = 0; j <= M; j++) {
            F u = tEnd * j / M;
            V v = bez(a, b, c, d, u), screen = map(v) * S;
            F radius = mix(r0, r1, u), pad = (radius + strength * 1.14 + 3) * S;
            xlo = min(xlo, screen.x - pad);
            xhi = max(xhi, screen.x + pad);
            ylo = min(ylo, screen.y - pad);
            yhi = max(yhi, screen.y + pad);
            zmax = max(zmax, v.ry(viewAngle).z + radius + strength * .36 + 3);
            if (j) {
                V dir = v - prev;
                F dr = (r1 - r0) * tEnd / M;
                pieces[j - 1] = {prev, dir.unit(), sqrt(dir.dot(dir)), radius - dr, dr};
            }
            prev = v;
        }
        // Trace just the small patch that bridges the two surfaces. Normal and
        // contact shading are then evaluated once across both, with no joint line.
        for (int y = max(1, (int)ylo); y <= min(N - 2, (int)yhi); ++y)
            for (int x = max(1, (int)xlo); x <= min(N - 2, (int)xhi); ++x) {
                Pix &px = pix[y * N + x];
                V q = (V{x / F(S) - x0, y / F(S) - y0, 0}.rz(-rotation)) * (1. / scale);
                q.x /= sx;
                q.y = q.y / sy + 320;
                if (q.y < 112 || q.y > 330 || (!moving && q.x * a.x < 0))
                    continue;
                if (!moving && sq(q.x - a.x) + sq(q.y - a.y) > (leg ? sq(96.) : sq(136.)))
                    continue;
                F floorZ = max(moving ? -125. : -8., px.z / (S * scale));
                if (floorZ > zmax)
                    continue;
                F start = zmax;

                F depth = start;
                V ray = q;
                for (int iter = 0; iter < 64 && depth > floorZ + .005; iter++) {
                    ray.z = depth;
                    q = ray.ry(-viewAngle);
                    F dl = 1e6, ratio = 0;
                    for (int j = 0; j < M; j++) {
                        F v, dd = pieces[j].nearest(q, v);
                        if (dd < dl) {
                            dl = dd;
                            ratio = tEnd * (j + v) / M;
                        }
                    }
                    // Vary the blend with distance to the torso, allowing the wrist to fold clear of the
                    // abdomen.
                    F dist = sqrt((q - a).dot(q - a));
                    F k = strength * smooth(96, 34, dist) * smooth(342, 307, q.y);
                    if (!leg) {
                        F lower = smooth(181, 223, q.y) * smooth(107, 43, q.z) *
                                  (state == Play || state == Celebrate || state == Wave ? 1. : .18);
                        k = (strength + 6 * lower) * smooth(115 + 21 * lower, 49 + 17 * lower, dist) *
                            smooth(113, 153, q.y);
                    }
                    if (k > 0.1 && dl < k + 5) {
                        // Project onto the continuous tapered Bezier spine, avoiding facet bands.
                        for (int j = 0; j < 3; j++) {
                            V u = bez(a, b, c, d, ratio) - q;
                            V v = ((b - a) * sq(1 - ratio) + (c - b) * (2 * ratio * (1 - ratio)) +
                                   (d - c) * sq(ratio)) *
                                  3;
                            V h = mix(c - b * 2 + a, d - c * 2 + b, ratio) * 6;
                            F speed = v.dot(v);
                            F step = (u.dot(v) - (r1 - r0) * sqrt(u.dot(u))) /
                                     max(speed * .4, speed + u.dot(h));
                            ratio = clamp(ratio - clamp(step, -.075, .075), 0., tEnd);
                        }
                        V u = bez(a, b, c, d, ratio) - q;
                        dl = sqrt(u.dot(u)) - mix(r0, r1, ratio);
                    }
                    F db = torso(q);
                    F h = max(0., k - abs(dl - db));
                    F delta = min(db, dl) - h * h * h / (6 * k * k + 1e-9);
                    if (delta < .012) {
                        if (h > .045 && k > .05 && ratio < tEnd - .002) {
                            F pigment = leg ? smooth(-36., -4., (q - footOrigin).dot(footDirection))
                                            : smooth(.68, 1.03, ratio);
                            F weight = (dl < db ? 1 - .5 * sq(h / k) : .5 * sq(h / k));
                            V color = mix(yellow, brown, weight * pigment);
                            if (px.z > -900 && px.r > 238 && px.b > 60)
                                color = mix(color, V{px.r, px.g, px.b}, 1 - weight);
                            F z = depth * S * scale;
                            // Match the tapered surface to the mesh where the two depth fields meet.
                            if (px.z > -900 && z - px.z < 5 * S) {
                                F fade =
                                    smooth(0., min(k * .85, 9.), h) * smooth(tEnd, tEnd - .07, ratio);
                                F match = mix(fade, 1., smooth(1.2 * S, 5 * S, z - px.z));
                                z = mix(F(px.z), z, match);
                                color = mix(V{px.r, px.g, px.b}, color, match);
                            }
                            px = {(float)z, (float)color.x, (float)color.y, (float)color.z, 0};
                        }
                        break;
                    }
                    depth -= max(.01, delta * .81);
                }
            }
    }
    void foot(int s, F angle, F dy) {

        V a = V{s * 51., 249, 17}, b = {s * 74., 276, 35}, c = {s * 80., 293, 64},
          d = {s * 88., 302 + dy, 86};
        if (state == Travel) {
            a = {s * 42., 249, 15};
            b = {s * 63., 280, 26};
            c = {s * 58. + angle * 9, 306, 31};
            d = {s * 64. + angle * 18, 325 + dy, 50};
        }
        if (state != Travel) {
            d.x += yaw * 23;
            d.z -= s * yaw * 26;
        }
        if (moving) {
            F kick = stride * s, tuck = (1 - abs(stride)) * (s * cos(t) > 0 ? 1. : 0.);
            if (row == 4)
                tuck = hop;
            a = {s * 40., 251, 5};
            b = {s * 53., 284, 6 + 10 * kick};
            c = {s * (52. + hop * 15), 309 - 13 * tuck, 9 + 41 * kick};
            d = {s * (52. + hop * 26), 331 - 25 * tuck - 10 * abs(kick), 15 + 68 * kick};
        }
        footOrigin = d;
        footDirection = (d - bez(a, b, c, d, .60)).unit();
        mat = 7;
        tube(a, b, c, d, 33, 18, [](F) { return yellow; }, 48);
        join(a, b, c, d, 33, 18, true);
        ball(d, {20, 17, 18}, brown, -.29 * s);
        mat = 0;
        for (int i = -1; i < 2; i++)
            ball(d + V{F(i * 10 + s * 3), 2 - abs(i) * 1., 9. - abs(i) * 2}, {9, 13.5, 14}, brown,
                 s * .2);
    }
    void arm(V a, V b, V c, V d, F size = 1) {
        tube(
            a, b, c, d, 24 * size, 16.2 * size,
            [&](F u) { return mix(yellow, brown, smooth(.68, 1.03, u)); }, 48);
        join(a, b, c, d, 24 * size, 16.2 * size, false);
        V h = (d - c).unit(), k = h.cross({0, 0, 1}).unit();
        for (int i = -1; i <= 1; i++) {
            V tip = d + (k * (9. * i) + h * (8. - 2 * abs(i))) * size;
            ball(tip, V{8.5, 8.5, 9} * size, brown);
        }
    }
    // 姿势、行专属表情、视线和手脚的运动曲线。
    void render() {
        t = tau * idx / 25.;
        F w = sin(t), h = cos(t);
        scale = .954;
        sy = .963 + .012 * w;
        y0 = 320;
        x0 = 183;
        yaw = -.265 + .04 * w;
        tilt = .032 * sin(t - .4);
        side = 20 + 1.7 * w;
        nod = -.105 + .014 * h;
        blink = 1 - .96 * exp(-sq((t - 4.27) / .245));
        look = -1.7;
        looky = 2.96;
        F nibble = pow(.5 - .5 * cos(t), 2);
        if (state == Snack) {
            nod = -.105 - .055 * nibble + .018 * h;
            tilt = .05 * sin(t - .5);
            smile = .76;
            blink = 1 - .99 * exp(-sq((t - tau * 20 / 25) / .154));
            look = -1.1 + 1.6 * nibble;
            looky = 1.05 + .42 * nibble;
        }
        if (state == Play) {
            tilt = .185 * w;
            yaw = -.09 + .135 * h;
            side = 8 + 12 * w;
            smile = 1.56;
            blink = sin(2 * t) > .10 ? 0 : 1;
            looky = 0;
            nod = .01;
            sy = .941 + .035 * sin(2 * t);
        }
        if (state == Sleep) {
            sy = .822 + .013 * w;
            sx = 1.015 - .006 * w;
            nod = -.17;
            tilt = -.29 + .025 * h;
            side = -6;
            yaw = -.23;
            smile = .43;
            blink = 0;
        }
        if (state == Type) {
            tilt = .014 * sin(t * 4) + .035 * w;
            nod = -.115 + .04 * sin(t * 4);
            look = -1.7 + 1.12 * sin(t * 2);
            looky = 2.8 + 1.0 * sin(t * 2);
            sy = .96 + .008 * sin(t * 4);
            blink *= .93;
            smile = .86;
        }
        if (state == Wave) {
            nod = .005 + .055 * sin(t * 2);
            looky = -1;
            look = 1.45;
            side = 6;
            yaw = -.05;
            tilt = .046 - .082 * w;
            smile = .18;
            sy = .948 + .029 * sin(t * 2);
        }
        if (state == Celebrate) {
            sy = .933 + .035 * sin(t * 2);
            tilt = -.08 + .125 * w;
            yaw = -.065;
            side = 6;
            nod = -.01;
            smile = 1.57;
            blink = 0;
        }
        if (state == Travel) {
            scale = .912;
            rotation = .125 * w;
            x0 -= 30 * w;
            y0 = 305 + 5 * cos(t * 2);
            tilt = -.085 * sin(t - .4);
            yaw = .16 * sin(t - .2);
            looky = -4;
            look = .2;
            smile = -.23;
            sy = .971;
            blink = 1;
            side = 0;
            nod = 0;
        }
        moving = (row == 1 || row == 2 || row == 4 || row >= 11);
        if (moving) {
            F directions[] = {0, 78, -78, 0, 0, 0, 0, 0, 0, 0, 0, 180, 0, 132, -132, 42, -42};
            viewAngle = directions[row] * pi / 180;
            t = col * pi * .5;
            stride = sin(t);
            scale = .896;
            sx = 1;
            sy = .956;
            x0 = 180;
            y0 = 312 - 11 * abs(stride);
            side = 0;
            rotation = 0;
            yaw = .045 * stride;
            tilt = -.058 * stride;
            nod = -.062;
            look = 0;
            looky = -.95;
            blink = 1;
            smile = 1.18;
            if (row == 4) {
                F bounce[] = {0, .36, 1, .23};
                hop = bounce[col];
                stride = 0;
                sy = col == 0 ? .80 : col == 3 ? .88 : .94;
                scale = .824;
                y0 = 316 - 56 * hop;
                tilt = .065 * hop;
                nod = .13 * hop;
                yaw = 0;
                smile = 1.65;
                if (col == 2)
                    blink = 0;
            }
        }
        if (row == 9 || row == 10 || (row == 0 && col == 6)) {
            F az = ((row - 9) * 8 + col) * tau / 16, r = (row == 0 ? 0 : 5.48);
            look = r * sin(az);
            looky = -1.25 - r * cos(az);
            yaw = -.04;
            nod = 0;
            tilt = 0;
            side = 10;
        }
        if (row == 5) {
            F droop[] = {.18, .74, 1, .62};
            F q = droop[col];
            sy = .965 - .135 * q;
            smile = -1.4;
            tilt = -.18 * q;
            nod = -.24 * q;
            blink = col == 2 ? 0 : 1;
            looky = 3;
        }
        if (row == 6) {
            look = col < 2 ? -3 : 3;
            looky = -3;
            nod = .025;
            tilt = col == 0 ? 0 : .064;
            side = 11;
            yaw = -.03;
            blink = 1;
            smile = .68;
            sy = col == 2 ? .985 : .956;
        }
        if (row == 8) {
            look = col < 2 ? -4 : 1;
            looky = 3;
            nod = -.19 + .03 * h;
            tilt = .11 * w;
            side = 11 - 6 * w;
            sy = .93;
            blink = 1;
        }
        base();
        for (int s : {-1, 1}) {
            F step = state == Play ? -4 - 7 * sin(t) * s : state == Travel ? 7 * sin(2 * t) * s : 0;
            foot(s, w, step);
            F lift = state == Type ? max(0., s * sin(t * 4)) : 0.;
            V a = {s * 60. - 10, 188, 33. + s * 37}, b = {s * 94. - 9, 246, 87. + s * 18},
              c = {s * 78. - 20, 276, 180}, d = {s * 24. - 33, 256 - 16 * lift - s * 4, 197. + s * 12};
            if (state == Snack && s == 1) {
                a = {60, 184, 40};
                b = {103, 224, 80};
                c = {101 - 16 * nibble, 230 - 36 * nibble, 127};
                d = {49 - 32 * nibble, 204 - 50 * nibble, 161};
            }
            if (state == Play || state == Celebrate) {
                F pulse = state == Play ? s * w : sin(2 * t);
                a = {s * 63., 188, 26};
                b = {s * 93., 202, 50};
                c = {s * 125., 171 - 26 * pulse, 68};
                d = {s * 126., 142 - 38 * pulse, 86};
                if (state == Celebrate)
                    d.y -= 18;
            }
            if (state == Sleep) {
                a = {s * 63., 174, 32};
                b = {s * 96., 224, 79};
                c = {s * 93., 251, 155};
                d = {s * 39. + 14, 236 + 3 * w, 184};
            }
            if (state == Wave && s == 1) {
                a = {63, 184, 24};
                b = {112, 218, 56};
                c = {119, 170, 82};
                d = {118 + 12 * sin(3 * t), 140 - 12 * cos(3 * t), 96};
            }
            if (state == Travel) {
                a = {s * 58., 191, 30};
                b = {s * 102., 210, 88};
                c = {s * 99., 252, 143};
                d = {s * 59., 249, 244};
            }
            F raised = (state == Play || state == Celebrate || (state == Wave && s == 1))
                           ? smooth(182, 90, d.y)
                           : 0;
            V anchor = head({s * 44., 176 - 3 * raised, 19.});
            // The upper arm departs the rib cage tangentially before curling toward the hand.
            if (state == Play || state == Celebrate || (state == Wave && s == 1)) {
                b = {s * (97. + 4 * raised), 217 - 14 * raised, 29 + 7 * raised};
                c.x = s * (122. + 8 * raised);
                c.y += 14;
                c.z = 55 + 5 * raised;
            } else if (s == 1 && (state == Snack || state == Type)) {
                b = {115, 194, 58};
                if (state == Snack) {
                    b = {118 + 6 * nibble, 207 + 9 * nibble, 63};
                    c = {111 - 6 * nibble, 247 - 11 * nibble, 154};
                } else
                    c = {90, 275, 156};
            } else {
                b.x = s * 105.;
                b.y -= 10;
                b.z = 60;
            }
            a = anchor;
            if (moving) {
                F swing = -s * stride;
                a = {s * 49., 175, 2};
                b = {s * 101., 191, 6 + 20 * swing};
                c = {s * 113., 228, 15 + 57 * swing};
                d = {s * 111., 248 - 26 * abs(swing), 39 + 74 * swing};
                if (row == 4) {
                    b = {s * 100., 195, 17};
                    c = {s * 133., 219 - 75 * hop, 28};
                    d = {s * 142., 221 - 114 * hop, 42};
                }
            }
            arm(a, b, c, d);
        }
        props();
    }
    void props();
    vector<float> occlusion = vector<float>(N * N), occ2 = vector<float>(N * N);
    void blur() {
        for (int st : {1, N, 1, N}) {
            for (int y = 1; y < N - 1; y++)
                for (int x = 1, i = y * N + x; x < N - 1; x++, i++) {
                    F z = pix[i].z;
                    if (z < -1000)
                        continue;
                    F sum = occlusion[i] * 6., w = 6;
                    for (int a : {-1, 1})
                        for (int r = 1; r <= 7; r++) {
                            int h = i + st * a * r;
                            if (h < 0 || h >= N * N || abs(pix[h].z - z) > 20)
                                break;
                            F wt = (8. - r) * .76;
                            sum += wt * occlusion[h];
                            w += wt;
                        }
                    occ2[i] = sum / w;
                }
            swap(occ2, occlusion);
        }
    }
    V shade(int x, int y) {
        auto &p = pix[y * N + x];
        F z = p.z;
        auto dz = [&](int dx, int dy) -> F {
            F a = pix[(y + dy) * N + x + dx].z - z, b = z - pix[(y - dy) * N + x - dx].z;
            if (abs(a - b) > 3)
                return abs(a) < abs(b) ? a : b;
            return .5 * (a + b);
        };
        V n = V{-dz(1, 0), -dz(0, 1), 1}.unit();
        V light = V{-.48, -.83, .57}.unit(), rim = V{.55, -.73, -.49}.unit(),
          back = V{-.66, -.51, -.57}.unit();
        F ao = 0, shadow = 0;
        static const auto dirs = []() {
            array<V, 16> a;
            for (int i = 0; i < 16; i++)
                a[i] = {cos(i * tau / 16), sin(i * tau / 16), 0};
            return a;
        }();
        for (auto dir : dirs) {
            F hi = 0, shade = 0;
            for (int r : {3, 7, 14, 26, 44, 70, 105}) {
                int dx = round(r * dir.x), dy = round(r * dir.y), xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= N || yy >= N)
                    break;
                F h = pix[yy * N + xx].z - z;
                if (h < -115 || h > 300)
                    continue;
                F f = (dx * n.x + dy * n.y + h * n.z - .45) / sqrt(r * r + h * h);
                hi = max(hi, f * (1. - smooth(33, 205., sqrt(r * r + h * h))));
                if (dir.dot(light) > .43)
                    shade = max(shade, smooth(.05, 1.8, h / r) * (1. - smooth(25, 158, r)));
            }
            ao += hi;
            shadow += shade;
        }
        ao /= 16;
        shadow /= 5;
        V c{p.r, p.g, p.b};
        if (p.mat == 4)
            return c;
        F bright = n.dot(light);
        F diffuse = .655 + .345 * sat((bright + .45) / 1.3);
        F edge = pow(sat(1 - n.z), 3);
        F spec = pow(sat(n.dot((light + V{0, 0, 1}).unit())), p.mat == 2 ? 26 : 12);
        if (p.mat == 2)
            return c * .72 + V{34, 32, 29} * spec + V{14, 12, 9} * edge;
        if (p.mat == 3)
            return c * .92;
        F shade = 1.;
        occlusion[y * N + x] = p.mat == 1 ? .2 * ao + .06 * shadow : .67 * ao + .115 * shadow;
        if (p.mat == 1)
            diffuse = .8 + .20 * sat((bright + .5) / 1.24);
        F k = sat((1 - diffuse + .07) * 1.55);
        V out = c * V{diffuse + .15 * k, diffuse - .07 * k, diffuse - .132 * k} * max(.28, shade);
        F r = pow(sat(n.dot(rim)), 2.6) + pow(sat(n.dot(back)), 2.8);
        out = out + V{1, .86, .64} * ((p.mat == 1 ? 5 : 12) * spec + max(.0, bright - .4) * 16) * shade;
        if (p.mat != 1) {
            out = out + V{1, .94, .8} * (88 * r + edge * 20) * sat(1 - ao * .5 - shadow * .2);
        }
        return out;
    }
    bool save() {
        vector<uint8_t> out(360 * 360 * 4);
        vector<V> surf(N * N);
        for (int y = 1; y < N - 1; y++)
            for (int x = 1; x < N - 1; x++)
                if (pix[y * N + x].z > -1000)
                    surf[y * N + x] = shade(x, y);
        blur();
        for (int y = 0; y < 360; y++)
            for (int x = 0; x < 360; x++) {
                F opacity = 0;
                V rgb{};
                for (int j = 0; j < S; j++)
                    for (int i = 0; i < S; i++) {
                        int xx = x * S + i, yy = y * S + j;
                        auto &p = pix[yy * N + xx];
                        if (p.z > -1000 && xx >= 1 && yy >= 1 && xx < N - 1 && yy < N - 1) {
                            rgb = rgb + surf[yy * N + xx] * (1 - occlusion[yy * N + xx]);
                            opacity += 1;
                        } else if (state != Travel) {
                            F a = .245 * exp(-sq((x - 177) / 93.) - sq((y - 318) / 8.)) +
                                  .20 * exp(-sq((x - 180) / 75.) - sq((y - 316) / 4.));

                            if (a > .008) {
                                rgb = rgb + V{95, 46, 16} * a;
                                opacity += a;
                            }
                        }
                    }
                if (opacity > 0) {
                    rgb = rgb * (1. / opacity);
                    int j = (y * 360 + x) * 4;
                    for (F cc : {rgb.x, rgb.y, rgb.z, opacity * 255. / (S * S)})
                        out[j++] = (uint8_t)clamp(cc + .5, 0., 255.);
                }
            }

        const string path = "frames/" + to_string(row) + "-" + to_string(col) + ".rgba";
        ofstream file(path, ios::binary);
        file.write(reinterpret_cast<const char *>(out.data()), out.size());
        file.close();
        if (!file)
            fprintf(stderr, "Cannot write %s\n", path.c_str());
        return bool(file);
    }
};

int main() {
    atomic<int> job{0};
    atomic<bool> failed{false};
    vector<thread> threads;
    unsigned count = clamp(thread::hardware_concurrency(), 1u, 7u);
    for (unsigned j = 0; j < count; j++)
        threads.emplace_back([&]() {
            while (!failed) {
                int k = job++;
                if (k >= 17 * 8)
                    break;
                int r = k / 8, c = k % 8;
                bool gaze = (r == 9 || r == 10 || (r == 0 && c == 6));
                if (c >= 4 && !gaze)
                    continue;
                Render f;
                f.row = r;
                f.col = c;
                f.state = tracks[r].pose;
                f.idx = gaze ? 0 : tracks[r].phase[c];
                f.render();
                if (!f.save())
                    failed = true;
            }
        });
    for (auto &th : threads)
        th.join();
    return failed ? 1 : 0;
}

// 睡帽、饼干、电脑和桌子等道具同模型一起渲染。
void Render::props() {
    F w = sin(t), f = cos(t);
    auto star = [&](V pos, F sz, F ang, V col) {
        mat = 4;
        mesh(50, 12, [&](F u, F v) {
            F a = u * tau, r = (.32 + .68 * pow(abs(cos(2 * a)), 6)) * sz;
            return Vertex{pos + V{cos(a) * r * v, sin(a) * r * v, 0}.rz(ang), col};
        });
        mat = 0;
    };
    auto heart = [&](V pos, F sz, F ang) {
        mat = 0;
        mesh(64, 40, [&](F u, F v) {
            F a = u * tau, b = pi * (v - .5);
            V x{16 * pow(sin(a), 3), -13 * cos(a) + 5 * cos(2 * a) + 2 * cos(3 * a) + cos(4 * a), 0};
            return Vertex{pos + (x * cos(b) + V{0, 0, 7 * sin(b)}).rz(ang) * sz, V{255, 112, 129}};
        });
    };
    auto H = [&](V p) { return head(p + V{0, 35, 0}); };
    mesh(96, 65, [&](F u, F v) {
        F a = tau * u, b = v * pi * .5;
        F x = 23 * sin(b) * sin(b), r = 65 * cos(b);
        V z = {x + sin(a) * r, 28 - 56 * sin(b) + 7 * cos(a) * cos(b), cos(a) * r * .91 - 3};
        return Vertex{H(z), mix(pink, frost, .44 * v)};
    });
    mesh(128, 36, [&](F u, F v) {
        F a = tau * u, b = tau * v, r = 62 + 9 * cos(b);
        return Vertex{H({r * sin(a), 26 + 11 * sin(b) + 5 * cos(a), r * .95 * cos(a)}),
                      hatBand};
    });
    ball(H({46, 2, 0}), {29, 24, 29}, pink, .36);
    orb(H({72, 18 + 4 * sin(t - .4), 20}), 17, frost);

    if (moving)
        return;
    if (state == Sleep) {
        V pos = {99 + 3 * f, 111 - 10 * w, 153};
        mat = 4;
        for (int j = 0; j < 2; j++) {
            F r = (j == 0 ? 8. : 12.) * (.93 + .10 * sin(t + j));
            V z = pos + V{j * 27., -38. * j, 0};
            auto P = [&](F x, F y) { return z + V{x, y, 0}.rz(.18 * sin(t + j)) * r; };
            V c = {177, 136, 190};
            line(P(-.72, -1), P(.72, -1), 2.65, c);
            line(P(.72, -1), P(-.72, 1), 2.65, c);
            line(P(-.72, 1), P(.72, 1), 2.65, c);
        }
        mat = 0;
    }
    if (state == Snack) {
        F u = pow(.5 - .5 * cos(t), 2);
        V p = {35 - 32 * u, 182 - 48 * u, 156};
        mat = 0;
        ball(p, {15.6, 15, 5}, V{255, 190, 80}, -.32, -.22);
        for (int j = 0; j < 7; j++) {
            F a = j * tau / 7;
            orb(p + V{13 * cos(a), 12 * sin(a), 0}, 3.55, {255, 200, 90});
            orb(p + V{9 * cos(a), 8 * sin(a), 4.1}, 1.4, {185, 119, 45});
        }
        ball(p + V{0, -.8, 5.2}, {4.5, 4.5, 1.8}, V{255, 219, 131});
    }
    if (state == Play) {
        for (int s : {-1, 1}) {
            F p = .5 + .5 * s * f;
            heart({s * (124 + 9 * p), 72 - 26 * p, 169}, .67 + .59 * p, .23 * s);
            star({s * 144., 86 - 17 * p, 168}, 6 + 6 * (1 - p), w * .32, {255, 176, 50});
        }
    }
    if (row == 6) {
        V p = {121, 64 + 6 * sin(2 * t), 100};
        V rose = {255, 100, 93};
        ball(p, {23, 25, 12}, rose, .13);
        tube(
            p + V{-8, 15, 0}, p + V{-12, 19, 0}, p + V{-17, 23, 0}, p + V{-22, 27, 0}, 9, 1,
            [&](F) { return rose; }, 16);
        mat = 4;
        line(p + V{0, -13, 13}, p + V{0, 1, 13}, 3.3, white);
        orb(p + V{0, 11, 13}, 3.25, white);
        mat = 0;
    }
    if (state == Celebrate) {
        for (int s : {-1, 1}) {
            star({s * 121., 69 + s * 13. + 6 * w, 167}, 15 + s * 5 * w, .24 * f, {255, 166, 42});
            star({s * 98., 46. - s * 14., 165}, 8 + s * 3 * f, -.25 * w, {255, 210, 78});
            for (int j = 0; j < 5; j++) {
                F p = fmod(t / tau + .21 * j + .05 * s + 1, 1.);
                V pos = {s * (88 + 58 * p + 12 * cos(13 * j)), 47 + 189 * p, 151};
                F a = 3 * t + j;
                V h = {5 * sin(a) * sin(p * pi), 5 * cos(a) * sin(p * pi), 0};
                V col[4] = {{255, 136, 137}, {138, 198, 180}, {255, 188, 53}, {174, 146, 238}};
                if (p > .03 && p < .97)
                    line(pos - h, pos + h, 3 * sin(p * pi), col[j % 4]);
            }
        }
    }
    if (state == Sleep) {
        V pillow = {14, 244 + 1.9 * w, 128};
        ball(pillow, {75, 52, 43}, V{255, 195, 189}, .025 * w);
        for (int j : {-1, 1})
            ball(pillow + V{j * 51., -37, 0}, {16, 25, 18}, V{255, 195, 189}, j * .54);
        for (int j : {-1, 1})
            curve(pillow + V{j * 23., -20, 42}, pillow + V{j * 20., -14, 43},
                  pillow + V{j * 14., -14, 43}, pillow + V{j * 12., -20, 43}, 1.45, brown);
        ball(pillow + V{0, -12, 44}, {4, 3, 2}, brown);
    }
    if (state != Travel && state != Sleep) {
        // A soft crimped biscuit pouch rests against the right foot.
        V center = {116, 282, 179};
        auto P = [&](V local) { return center + local.rz(.13); };
        mesh(84, 62, [&](F u, F v) {
            F a = tau * u, b = pi * v, edge = pow(abs(2 * v - 1), 4);
            V z = {sin(a) * (32 - 4 * sin(b)), v * 63 - 31,
                   (3 + 12 * sin(b)) * cos(a) + 1.5 * sin(67 * sin(a)) * edge};
            return Vertex{P(z), v < .1 || v > .90 ? V{239, 144, 38} : V{255, 196, 50}};
        });
        ball(P({0, 1, 14}), {19, 18, 3.5}, V{255, 236, 178});
        ball(P({0, 1, 18}), {13, 13, 3.6}, V{218, 139, 63});
        for (int j = 0; j < 5; j++)
            orb(P({7 * cos(j * tau / 5), 1 + 7 * sin(j * tau / 5), 21}), 2.1, brown);
    }
    {
        int s = -1;
        V metal = {183, 153, 143}, hi = {255, 229, 210}, base = {128, 99, 89};
        if (state != Travel) {
            V oak = {219, 144, 84}, light = {251, 201, 149};
            for (int j : {-1, 1}) {
                V pt = {-43. + j * 95, 292, 193};
                line(pt, pt + V{3. * j, 23, 0}, 7, oak);
            }
            box({-154, 291, 268}, {68, 291, 268}, {68, 284, 161}, {-154, 284, 161}, 6, oak);
            box({-154, 285, 268}, {68, 285, 268}, {68, 270, 135}, {-154, 270, 135}, 4.7, light);
        }
        V origin = state == Travel ? V{0, 274, 227} : V{-84, 279, 232};
        auto L = [&](F x, F y, F z) { return origin + V{s * x, y + .18 * z, z}.ry(.62 * s); };
        V a = L(-74, 0, 0), b = L(74, 0, 0), c = L(74, 0, -78), d = L(-74, 0, -78);
        box(a, b, c, d, 4, base);
        box(a - V{0, 5, 0}, b - V{0, 5, 0}, c - V{0, 5, 0}, d - V{0, 5, 0}, 2, metal);
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 10; i++)
                ball(L(-57 + i * 12, -7, -14 - j * 11), {5, 1.4, 4}, base);
        // The keyboard deck slopes away from the viewer.
        auto laptop = [&](F x, F y, F z) { return L(x, y - 5 + .078 * x, z - .22 * y); };
        V aa = laptop(-70, 0, 0), bb = laptop(70, 0, 0), cc = laptop(70, -87, 0),
          dd = laptop(-70, -87, 0);
        box(aa, bb, cc, dd, 3.45, metal);
        line(dd, cc, 2.2, hi);
        line(aa, bb, 2.8, base);
        V logo = laptop(0, -44, 4.6);
        ball(logo, {12, 10, 2.3}, white, .06 * s, .48 * s, -.18);
        ball(logo + V{0, -7, 0}, {8, 9, 2.1}, white, .06 * s, .48 * s, -.18);
        orb(logo + V{-3, -7, 4.7}, 1.58, ink);
        orb(logo + V{3, -7, 4.7}, 1.58, ink);
    }
    if (state == Travel) {
        V p = head({64, 124, 48});
        V aqua = {119, 195, 253};
        ball(p, {7.5, 9, 8}, aqua);
        tube(
            p, p + V{0, -6, 0}, p + V{-2, -10, 0}, p + V{-4, -16, 0}, 7, 1, [&](F) { return aqua; }, 18);
        orb(p + V{-2, -1, 7}, 2, white);
    }
}
