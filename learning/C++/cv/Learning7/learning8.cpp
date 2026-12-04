// ============================================================
//  K-Means 聚类可视化 (C++ / SFML 3.0)
// ============================================================
/*
空格键 (Space)	单步执行。按一下，算法运行一次迭代（分配点 -> 重新计算中心点）。你可以观察圆环是如何一步步移动到点群中心的。
A 键	自动播放/暂停。按一下自动运行，再按一下暂停。非常适合看整体演变过程。
R 键	重置。重新生成 350 个全新的随机散点，并重新开始。
V 键	切换背景。开启或关闭背景的势力范围着色（Voronoi 图）。
+ 键	增加簇数量。增加一个聚类中心（K值+1，最高8个）。
- 键	减少簇数量。减少一个聚类中心（K值-1，最低1个）。
*/
//g++ learning8.cpp -o learning8 -std=c++20 -lsfml-graphics -lsfml-window -lsfml-system && ./learning8
#include <SFML/Graphics.hpp>
#include <vector>
#include <random>
#include <limits>
#include <cmath>
#include <string>
#include <iostream>
#include <optional>
#include <cstdint>

// ---------- 调色板 ----------
static const sf::Color PALETTE[8] = {
    sf::Color(231,  76,  60),   // 红
    sf::Color( 52, 152, 219),   // 蓝
    sf::Color( 46, 204, 113),   // 绿
    sf::Color(241, 196,  15),   // 黄
    sf::Color(155,  89, 182),   // 紫
    sf::Color(230, 126,  34),   // 橙
    sf::Color( 26, 188, 156),   // 青
    sf::Color(255, 121, 198)    // 粉
};

struct Point {
    float x, y;
    int cluster = -1;           // -1 表示未分配
};

// ---------- K-Means 核心 ----------
class KMeans {
public:
    std::vector<Point>        points;
    std::vector<sf::Vector2f> centroids;
    int  k         = 4;
    bool converged = false;
    std::mt19937 rng{ std::random_device{}() };

    // 随机生成样本点
    void generatePoints(int n, float w, float h) {
        points.clear();
        std::uniform_real_distribution<float> dx(60.f, w - 60.f);
        std::uniform_real_distribution<float> dy(60.f, h - 60.f);
        for (int i = 0; i < n; ++i)
            points.push_back({ dx(rng), dy(rng), -1 });
    }

    // K-Means++ 初始化质心
    void initCentroids() {
        centroids.clear();
        if (points.empty()) return;

        std::uniform_int_distribution<int> pick(0, (int)points.size() - 1);
        centroids.push_back({ points[pick(rng)].x, points[pick(rng)].y });

        std::vector<float> weight(points.size(), 0.f);
        for (int c = 1; c < k; ++c) {
            for (size_t i = 0; i < points.size(); ++i) {
                float best = std::numeric_limits<float>::max();
                for (auto& ce : centroids) {
                    float dx = points[i].x - ce.x, dy = points[i].y - ce.y;
                    float d  = dx * dx + dy * dy;
                    if (d < best) best = d;
                }
                weight[i] = best;
            }
            std::discrete_distribution<int> dd(weight.begin(), weight.end());
            int idx = dd(rng);
            centroids.push_back({ points[idx].x, points[idx].y });
        }
        for (auto& p : points) p.cluster = -1;
        converged = false;
    }

    // 执行一次迭代：分配 + 更新。返回是否有变化
    bool step() {
        if (centroids.empty() || points.empty()) return false;
        bool changed = false;

        // --- 分配 ---
        for (auto& p : points) {
            float best = std::numeric_limits<float>::max();
            int   bi   = 0;
            for (int i = 0; i < (int)centroids.size(); ++i) {
                float dx = p.x - centroids[i].x, dy = p.y - centroids[i].y;
                float d  = dx * dx + dy * dy;
                if (d < best) { best = d; bi = i; }
            }
            if (p.cluster != bi) { p.cluster = bi; changed = true; }
        }

        // --- 更新 ---
        for (int i = 0; i < (int)centroids.size(); ++i) {
            double sx = 0, sy = 0;
            int cnt = 0;
            for (auto& p : points)
                if (p.cluster == i) { sx += p.x; sy += p.y; ++cnt; }
            if (cnt > 0)
                centroids[i] = { (float)(sx / cnt), (float)(sy / cnt) };
        }

        converged = !changed;
        return changed;
    }
};

// ---------- 主程序 ----------
int main() {
    const unsigned W = 1000, H = 720;

    // 1. SFML 3: VideoMode 接受 sf::Vector2u
    sf::RenderWindow window(
        sf::VideoMode({W, H}),
        "K-Means  |  Space: step   A: auto   R: reset   V: voronoi   +/-: k   Click: add point");
    window.setFramerateLimit(60);

    // 2. 字体加载
    sf::Font font;
    bool hasFont = false;
    const char* fontPaths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
    };
    for (auto p : fontPaths) {
        // 3. SFML 3: loadFromFile 改为 openFromFile
        if (font.openFromFile(p)) { hasFont = true; break; }
    }

    KMeans km;
    km.generatePoints(350, W, H);
    km.initCentroids();
    km.step();                       // 先做一次分配，开场就有颜色

    bool  autoRun     = false;
    bool  showVoronoi = true;
    float acc         = 0.f;
    sf::Clock clock;

    while (window.isOpen()) {
        // 4. SFML 3: pollEvent 返回 std::optional<sf::Event>
        while (const std::optional event = window.pollEvent()) {
            
            if (event->is<sf::Event::Closed>()) {
                window.close();
            }

            // 5. SFML 3: 获取鼠标点击事件
            if (const auto* mouseBtn = event->getIf<sf::Event::MouseButtonPressed>()) {
                if (mouseBtn->button == sf::Mouse::Button::Left) {
                    km.points.push_back({ (float)mouseBtn->position.x,
                                          (float)mouseBtn->position.y, -1 });
                }
            }

            // 6. SFML 3: 获取键盘按键事件
            if (const auto* keyPress = event->getIf<sf::Event::KeyPressed>()) {
                switch (keyPress->code) {
                    case sf::Keyboard::Key::Space:    km.step();               break;
                    case sf::Keyboard::Key::A:        autoRun = !autoRun;      break;
                    case sf::Keyboard::Key::V:        showVoronoi = !showVoronoi; break;
                    case sf::Keyboard::Key::R:
                        km.generatePoints(350, W, H);
                        km.initCentroids();
                        break;
                    case sf::Keyboard::Key::Add:
                    case sf::Keyboard::Key::Equal:
                        if (km.k < 8) { ++km.k; km.initCentroids(); }
                        break;
                    case sf::Keyboard::Key::Subtract:
                    case sf::Keyboard::Key::Hyphen:
                        if (km.k > 1) { --km.k; km.initCentroids(); }
                        break;
                    default: break;
                }
            }
        }

        // ---------- 自动迭代 ----------
        float dt = clock.restart().asSeconds();
        if (autoRun) {
            acc += dt;
            if (acc > 0.4f) { acc = 0.f; km.step(); }
        }

        // ---------- 绘制 ----------
        window.clear(sf::Color(20, 24, 34));

        // 背景 Voronoi 着色
        if (showVoronoi && !km.centroids.empty()) {
            const int CELL = 8;
            // 7. SFML 3: sf::Quads 被移除，改用 Triangles 绘制矩形
            sf::VertexArray va(sf::PrimitiveType::Triangles);
            for (int y = 0; y < (int)H; y += CELL) {
                for (int x = 0; x < (int)W; x += CELL) {
                    float cx = x + CELL * 0.5f, cy = y + CELL * 0.5f;
                    int best = 0;
                    float bd = std::numeric_limits<float>::max();
                    for (int i = 0; i < (int)km.centroids.size(); ++i) {
                        float dx = cx - km.centroids[i].x;
                        float dy = cy - km.centroids[i].y;
                        float d  = dx * dx + dy * dy;
                        if (d < bd) { bd = d; best = i; }
                    }
                    sf::Color c = PALETTE[best % 8];
                    // 8. SFML 3: sf::Uint8 被 std::uint8_t 替代
                    sf::Color dim((std::uint8_t)(c.r * 0.16f),
                                  (std::uint8_t)(c.g * 0.16f),
                                  (std::uint8_t)(c.b * 0.16f));
                    float x0 = (float)x, y0 = (float)y;
                    float x1 = x0 + CELL, y1 = y0 + CELL;
                    
                    va.append(sf::Vertex({x0, y0}, dim));
                    va.append(sf::Vertex({x1, y0}, dim));
                    va.append(sf::Vertex({x1, y1}, dim));
                    
                    va.append(sf::Vertex({x0, y0}, dim));
                    va.append(sf::Vertex({x1, y1}, dim));
                    va.append(sf::Vertex({x0, y1}, dim));
                }
            }
            window.draw(va);
        }

        // 样本点
        sf::CircleShape dot(3.f);
        dot.setOrigin({3.f, 3.f}); // 9. SFML 3: setOrigin 需要 Vector2f
        for (auto& p : km.points) {
            dot.setPosition({p.x, p.y}); // SFML 3: setPosition 需要 Vector2f
            if (p.cluster >= 0 && p.cluster < 8)
                dot.setFillColor(PALETTE[p.cluster]);
            else
                dot.setFillColor(sf::Color(150, 155, 165));
            window.draw(dot);
        }

        // 质心
        for (int i = 0; i < (int)km.centroids.size(); ++i) {
            sf::CircleShape ring(12.f);
            ring.setOrigin({12.f, 12.f});
            ring.setPosition(km.centroids[i]);
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineThickness(3.f);
            ring.setOutlineColor(PALETTE[i % 8]);
            window.draw(ring);

            sf::CircleShape core(4.f);
            core.setOrigin({4.f, 4.f});
            core.setPosition(km.centroids[i]);
            core.setFillColor(sf::Color::White);
            window.draw(core);
        }

        // 状态文字
        if (hasFont) {
            std::string info =
                "k = " + std::to_string(km.k) +
                "    points = " + std::to_string(km.points.size()) +
                "    " + (km.converged ? "CONVERGED" : "iterating...") +
                "    auto = " + (autoRun ? "ON" : "OFF");
            // 10. SFML 3: Text 的构造参数顺序变了
            sf::Text t(font, info, 18);
            t.setPosition({12.f, 10.f});
            t.setFillColor(sf::Color(225, 228, 235));
            window.draw(t);
        }

        window.display();
    }
    return 0;
}