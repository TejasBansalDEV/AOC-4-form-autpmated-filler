#include "ocr.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace aoc {

namespace {
struct Blob { int x0 = INT_MAX, y0 = INT_MAX, x1 = 0, y1 = 0; vector<int> pixels; int width() const { return x1 - x0 + 1; } int height() const { return y1 - y0 + 1; } };
constexpr uint8_t Dark = 150;
constexpr size_t Most = 2000;

vector<Blob> blobs(const vector<uint8_t>& gray, int width, int height) {
    vector<bool> seen(gray.size());
    vector<Blob> list;
    vector<int> todo;
    for (int start = 0; start < (int)gray.size(); start++) {
        if (seen[(size_t)start] || gray[(size_t)start] >= Dark) continue;
        Blob b;
        seen[(size_t)start] = true;
        todo.push_back(start);
        while (!todo.empty()) {
            int p = todo.back(), x = p % width, y = p / width;
            todo.pop_back();
            if (b.pixels.size() < Most) b.pixels.push_back(p);
            b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x); b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y);
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                int nx = x + dx, ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                size_t q = (size_t)ny * (size_t)width + (size_t)nx;
                if (seen[q] || gray[q] >= Dark) continue;
                seen[q] = true;
                todo.push_back((int)q);
            }
        }
        list.push_back(std::move(b));
    }
    return list;
}
}

int eraseCommas(vector<uint8_t>& gray, int width, int height) {
    vector<Blob> all = blobs(gray, width, height);
    const int band = 32;
    std::map<int, vector<const Blob*>> rows;
    for (const Blob& b : all) if (b.height() >= 8 && b.width() <= b.height() * 2) for (int r = b.y0 / band; r <= b.y1 / band; r++) rows[r].push_back(&b);
    int count = 0;
    for (const Blob& c : all) {
        if (c.height() < 3 || c.pixels.size() >= Most) continue;
        auto near = rows.find(c.y0 / band);
        if (near == rows.end()) continue;
        const Blob *left = nullptr, *right = nullptr;
        for (const Blob* b : near->second) {
            if (b == &c || b->y0 >= c.y0 || b->y1 < c.y0 - 1) continue;
            if (b->x1 < c.x0 + 2 && (!left || b->x1 > left->x1)) left = b;
            if (b->x0 > c.x1 - 2 && (!right || b->x0 < right->x0)) right = b;
        }
        if (!left || !right) continue;
        double h = std::min(left->height(), right->height());
        if (std::abs(left->height() - right->height()) > h * 0.25 || std::abs(left->y1 - right->y1) > h * 0.2) continue;
        if (c.x0 - left->x1 > h * 0.45 || right->x0 - c.x1 > h * 0.45) continue;
        double base = (left->y1 + right->y1) / 2.0;
        bool small = c.height() <= h * 0.5 && c.width() <= h * 0.35 && c.y0 > base - h * 0.3, hangs = c.y1 - base > h * 0.1;
        if (!small || !hangs) continue;
        for (int p : c.pixels) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            int x = p % width + dx, y = p / width + dy;
            if (x >= 0 && x < width && y >= 0 && y < height) gray[(size_t)y * (size_t)width + (size_t)x] = 255;
        }
        count++;
    }
    return count;
}

} // namespace aoc
