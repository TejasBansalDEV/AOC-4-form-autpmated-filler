#include "ocr.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <set>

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

vector<Joint> closeCommas(vector<uint8_t>& gray, int width, int height) {
    vector<Blob> all = blobs(gray, width, height);
    auto blob = [&](int i) -> const Blob& { return all[(size_t)i]; };
    const int band = 32;
    std::map<int, vector<int>> rows;            // blobs by the strips of the page they touch
    for (int i = 0; i < (int)all.size(); i++) if (blob(i).height() >= 3) for (int r = blob(i).y0 / band; r <= blob(i).y1 / band; r++) rows[r].push_back(i);
    // The paper: a scan is seldom quite white.
    size_t often[256] = {};
    for (uint8_t g : gray) often[g]++;
    const uint8_t paper = (uint8_t)(std::max_element(often + Dark, often + 256) - often), faint = (uint8_t)std::max((int)Dark, paper - 40);

    // The next digit on one side. A 1 has much room around it, so what ends a piece is a comma or point in between, not the gap.
    auto beside = [&](int at, int side, double h, bool signs) {
        const Blob& now = blob(at);
        const double base = now.y1;
        int best = -1;
        auto gapTo = [&](const Blob& b) { return side < 0 ? now.x0 - b.x1 : b.x0 - now.x1; };
        for (int j : rows[(now.y0 + now.y1) / 2 / band]) {
            const Blob& b = blob(j);
            if (j == at || gapTo(b) < -2 || gapTo(b) > h * 0.7 || (side < 0 ? b.x0 >= now.x0 : b.x1 <= now.x1) || std::abs(b.y1 - base) > h * (signs ? 0.6 : 0.2)) continue;
            if (b.height() > h * (signs ? 1.6 : 1.18) || (b.height() < h * 0.7 && !(signs && b.width() > h * 0.2 && b.y1 < base - h * 0.25))) continue;
            if (best < 0 || gapTo(b) < gapTo(blob(best))) best = j;
        }
        if (best < 0) return best;
        for (int r : { (int)(base - h * 0.1) / band, (int)(base + h * 0.1) / band }) for (int j : rows[r]) {
            const Blob& b = blob(j);
            if (b.height() <= h * 0.5 && b.width() <= h * 0.35 && b.y0 > base - h * 0.3 && b.y0 < base + h * 0.15 && gapTo(b) >= -2 && gapTo(b) < gapTo(blob(best))) return -1;
        }
        return best;
    };

    struct Comma { int left, right; double h; int from, to, by; bool amount; };
    vector<Comma> commas;
    vector<int> small;
    for (int i = 0; i < (int)all.size(); i++) if (blob(i).height() >= 3 && blob(i).pixels.size() < Most) small.push_back(i);
    // From right to left, so that the last digits of a number stay where its column is.
    std::sort(small.begin(), small.end(), [&](int a, int b) { return blob(a).x0 > blob(b).x0; });
    std::map<int, size_t> before;               // a digit and the comma right of it
    vector<int> shift(all.size());
    vector<Joint> joints;
    for (int i : small) {
        const Blob& c = blob(i);
        int left = -1, right = -1;
        for (int j : rows[c.y0 / band]) {
            const Blob& b = blob(j);
            if (j == i || b.height() < 8 || b.width() > b.height() * 2 || b.y0 >= c.y0 || b.y1 < c.y0 - 1) continue;
            if (b.x1 < c.x0 + 2 && (left < 0 || b.x1 > blob(left).x1)) left = j;
            if (b.x0 > c.x1 - 2 && (right < 0 || b.x0 < blob(right).x0)) right = j;
        }
        if (left < 0 || right < 0) continue;
        const Blob &l = blob(left), &r = blob(right);
        const double h = std::min(l.height(), r.height()), base = (l.y1 + r.y1) / 2.0;
        if (std::abs(l.height() - r.height()) > h * 0.25 || std::abs(l.y1 - r.y1) > h * 0.2) continue;
        if (c.x0 - l.x1 > h * 0.6 || r.x0 - c.x1 > h * 0.45) continue;        // a 1 has more room on its right
        if (c.height() > h * 0.5 || c.width() > h * 0.35 || c.y0 <= base - h * 0.3) continue;
        // The tail of a comma is thin, and in a scan it is often only a shade. It tells a comma from a decimal point.
        vector<int> todo = c.pixels;
        std::set<int> seen(todo.begin(), todo.end());
        int low = c.y1;
        while (!todo.empty()) {
            int p = todo.back();
            todo.pop_back();
            low = std::max(low, p / width);
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                int x = p % width + dx, y = p / width + dy;
                if (x <= l.x1 || x >= r.x0 || y < c.y0 || y >= height || y > base + h * 0.5) continue;
                if (gray[(size_t)y * (size_t)width + (size_t)x] < faint && seen.insert(y * width + x).second) todo.push_back(y * width + x);
            }
        }
        if (low - base <= h * 0.1) continue;
        // Three digits follow, or two and one more comma. Anything else is a decimal point with a speck below it, or a date.
        int last = right;
        for (int n = right; n >= 0; n = beside(n, 1, h, false)) last = n;
        const double wide = blob(last).x1 - r.x0 + 1;
        auto next = before.find(last);
        const bool date = wide >= h * 2.5, amount = !date && (wide > h * 1.65 || (next != before.end() && commas[next->second].amount));
        if (!date && !amount) continue;
        Comma comma = { left, right, h, l.x0, l.x1, 0, amount };
        if (amount) {
            const int gap = std::max(2, (int)std::lround(h * 0.12));
            comma.by = shift[(size_t)right] + std::max(0, r.x0 - l.x1 - 1 - gap);
            joints.push_back({ r.x0 + shift[(size_t)right] - gap / 2.0, (double)std::min(l.y0, r.y0), (double)std::max(l.y1, r.y1) });
            // The digits of this piece, and a bracket or minus before them
            for (int at = left; at >= 0; at = beside(at, -1, h, blob(at).height() > h * 0.7)) {
                shift[(size_t)at] = comma.by;
                comma.from = std::min(comma.from, blob(at).x0);
            }
        }
        before[left] = commas.size();
        commas.push_back(comma);
    }
    const vector<uint8_t> old = gray;
    auto strip = [&](const Comma& c, int from, int to, auto&& f) {
        const Blob &l = blob(c.left), &r = blob(c.right);
        const int top = std::max(0, std::min(l.y0, r.y0) - 3), bottom = std::min(height - 1, (int)(std::max(l.y1, r.y1) + c.h * 0.4));
        for (int y = top; y <= bottom; y++) for (int x = std::max(0, from); x <= std::min(width - 1, to); x++) f((size_t)y * (size_t)width, x);
    };
    for (const Comma& c : commas) strip(c, c.amount ? c.from - 2 : c.to + 2, blob(c.right).x0 - 2, [&](size_t row, int x) { gray[row + (size_t)x] = paper; });
    for (const Comma& c : commas) if (c.amount) strip(c, c.from - 2, c.to + 1, [&](size_t row, int x) { if (x + c.by < width) { uint8_t& g = gray[row + (size_t)(x + c.by)]; g = std::min(g, old[row + (size_t)x]); } });
    return joints;
}

vector<Seen> joinPieces(vector<Seen> words, const vector<Joint>& joints) {
    // Letters that stand for digits when a comma beside them says that this is a number
    auto digits = [](string s) { for (char& c : s) c = c == 'O' || c == 'o' ? '0' : c == 'I' || c == 'l' || c == '|' ? '1' : c; return s; };
    auto number = [&](const string& s) { string d = digits(s); bool any = false; for (char c : d) { if (isDigit(c)) any = true; else if (!strchr("(),.-", c)) return false; } return any; };
    vector<bool> dead(words.size()), unsure(words.size());
    auto sameLine = [](const Seen& w, double top, double bottom) { return w.mid > top - 2 && w.mid < bottom + (bottom - top) * 0.3; };
    auto join = [&](size_t l, size_t r) {
        words[l].text = digits(words[l].text) + digits(words[r].text);
        words[l].text.erase(std::remove(words[l].text.begin(), words[l].text.end(), ','), words[l].text.end());
        words[l].right = std::max(words[l].right, words[r].right);
        words[l].height = std::max(words[l].height, words[r].height);
        if (unsure[r]) unsure[l] = true;
        dead[r] = true;
    };
    vector<Joint> order = joints;
    std::sort(order.begin(), order.end(), [](const Joint& a, const Joint& b) { return a.x < b.x; });
    for (const Joint& j : order) {
        double h = j.bottom - j.top + 1;
        int left = -1, right = -1;
        bool inside = false;
        for (size_t i = 0; i < words.size(); i++) {
            const Seen& w = words[i];
            if (dead[i] || !sameLine(w, j.top, j.bottom)) continue;
            if (w.left < j.x - h * 0.2 && w.right > j.x + h * 0.2) { inside = true; break; }
            if (w.right <= j.x + h * 0.2 && w.right > j.x - h * 0.6 && (left < 0 || w.right > words[(size_t)left].right)) left = (int)i;
            if (w.left >= j.x - h * 0.2 && w.left < j.x + h * 0.6 && (right < 0 || w.left < words[(size_t)right].left)) right = (int)i;
        }
        if (inside) continue;
        bool l = left >= 0 && number(words[(size_t)left].text), r = right >= 0 && number(words[(size_t)right].text);
        if (l && r) join((size_t)left, (size_t)right);
        else if (l && right < 0) unsure[(size_t)left] = true;
        else if (r && left < 0) unsure[(size_t)right] = true;
    }
    // A comma that is still there at the end or the start of a piece
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < words.size(); i++) {
            if (dead[i] || words[i].text.size() < 2 || words[i].text.back() != ',' || !number(words[i].text)) continue;
            for (size_t k = 0; k < words.size(); k++) {
                if (k == i || dead[k] || std::fabs(words[k].mid - words[i].mid) > words[i].height * 0.4 || words[k].left < words[i].right - 2 || words[k].left > words[i].right + words[i].height * 1.2 || !isDigit(words[k].text[0]) || !number(words[k].text)) continue;
                join(i, k);
                again = true;
                break;
            }
        }
    }
    // "1  5000": closer than two columns ever stand, but not one word. Whether this is 15000 or not cannot be told.
    auto plain = [](const string& t) { return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return isDigit(c) || c == '.'; }); };
    for (size_t i = 0; i < words.size(); i++) for (size_t k = 0; !dead[i] && k < words.size(); k++) {
        const Seen &l = words[i], &r = words[k];
        if (k == i || dead[k] || l.text.size() > 3 || r.text.size() < 3 || !plain(l.text) || !plain(r.text) || std::fabs(l.mid - r.mid) > l.height * 0.4) continue;
        double gap = r.left - l.right;
        if (gap >= l.height * 0.45 && gap < l.height * 1.1) unsure[i] = unsure[k] = true;
    }
    // What is left of a broken number stays one thing, so that it fills one column and not two.
    for (size_t i = 0; i < words.size(); i++) for (size_t k = 0; !dead[i] && unsure[i] && k < words.size(); k++) {
        if (k == i || dead[k] || !unsure[k] || std::fabs(words[k].mid - words[i].mid) > words[i].height * 0.4 || words[k].left < words[i].left || words[k].left - words[i].right > words[i].height * 3) continue;
        words[i].right = std::max(words[i].right, words[k].right);
        dead[k] = true;
    }
    vector<Seen> out;
    for (size_t i = 0; i < words.size(); i++) if (!dead[i]) { if (unsure[i]) words[i].text = "?"; out.push_back(words[i]); }
    return out;
}

double straighten(vector<Seen>& words) {
    if (words.size() < 12) return 0;
    vector<double> high, at(words.size());
    for (const Seen& w : words) high.push_back(w.height);
    std::nth_element(high.begin(), high.begin() + (long)high.size() / 2, high.end());
    const double near = std::max(2.0, high[high.size() / 2] * 0.15);
    // With the right slope most words stand level with many others.
    auto level = [&](double slope) {
        for (size_t i = 0; i < words.size(); i++) at[i] = words[i].mid - slope * words[i].left;
        std::sort(at.begin(), at.end());
        double sum = 0;
        for (size_t i = 0, from = 0, to = 0; i < at.size(); i++) {
            while (at[i] - at[from] > near) from++;
            while (to < at.size() && at[to] - at[i] <= near) to++;
            sum += (double)(to - from);
        }
        return sum;
    };
    double best = 0, most = level(0) * 1.03;            // a straight page stays as it is
    for (int step = 1; step <= 90; step++) for (double slope : { step * 0.0005, step * -0.0005 }) if (double sum = level(slope); sum > most) { most = sum; best = slope; }
    if (best != 0) for (Seen& w : words) w.mid -= best * w.left;
    return best;
}

} // namespace aoc
