// ============================================================
// Р5. Сигнатурный сканер: Наивный поиск + Ахо-Корасик + КМП
//
// Сборка:
//   g++ -O2 -std=c++17 -o solution lb5.cpp
//
// Запуск:
//   ./solution --method naive IN OUT
//   ./solution --method ac    IN OUT
//   ./solution --method kmp   IN OUT
//   ./solution --worst N OUT
//   ./solution --gen K --seed S [--size N] OUT
//   ./solution --run-all K --seed S [--size N] DIR
// ============================================================

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <queue>
#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace std;
using Clock = chrono::steady_clock;
namespace fs = std::filesystem;

struct MatchResult {
    uint64_t count = 0;
    int64_t first_pos = -1;
};

// ============================================================
// Разбор входного файла (побайтово, io-format.md)
// ============================================================
struct ParsedInput {
    bool ok = false;
    size_t err_line = 0;
    vector<string> sigs;
    string data;
};

static string trim_spaces_tabs(string_view s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
    return string(s.substr(a, b - a));
}

static ParsedInput parse_input(const string& raw) {
    ParsedInput res;
    size_t pos = 0;
    size_t n = raw.size();
    size_t line_no = 0;

    bool found_header = false;
    bool found_data = false;

    // while (pos < n), а не pos <= n — иначе фантомная пустая строка
    // после последнего \n увеличивает line_no на 1 → err_line off-by-one.
    while (pos < n) {
        size_t nl = raw.find('\n', pos);
        bool has_nl = (nl != string::npos);
        size_t line_end = has_nl ? nl : n;

        string_view line(raw.data() + pos, line_end - pos);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        ++line_no;
        pos = has_nl ? (nl + 1) : n;

        if (!found_header) {
            string t = trim_spaces_tabs(line);
            if (t.empty()) continue;
            if (t != "SIGNATURES") {
                res.err_line = line_no;
                return res;
            }
            found_header = true;
            continue;
        }

        // Ищем строку, в точности равную "DATA"
        if (line == "DATA") {
            found_data = true;
            if (has_nl && pos <= n) {
                res.data.assign(raw.data() + pos, n - pos);
            }
            break;
        }

        // Пустые строки в списке сигнатур пропускаются;
        // для непустых сохраняются все байты как есть (включая пробелы).
        if (!line.empty()) {
            res.sigs.emplace_back(line.data(), line.size());
        }
    }

    if (!found_header || !found_data) {
        // Файл кончился без DATA → номер = число строк файла + 1
        res.err_line = line_no + 1;
        return res;
    }

    res.ok = true;
    return res;
}

// ============================================================
// 1. Наивный поиск: O(n * sum(|sig|)) в худшем случае
// ============================================================
static vector<MatchResult> search_naive(const vector<string>& sigs, const string& data) {
    vector<MatchResult> ans(sigs.size());
    const size_t n = data.size();

    for (size_t s_idx = 0; s_idx < sigs.size(); ++s_idx) {
        const string& sig = sigs[s_idx];
        const size_t m = sig.size();
        if (m == 0 || m > n) continue;

        uint64_t cnt = 0;
        int64_t first = -1;

        for (size_t i = 0; i + m <= n; ++i) {
            size_t j = 0;
            while (j < m && data[i + j] == sig[j]) {
                ++j;
            }
            if (j == m) {
                if (cnt == 0) first = (int64_t)i;
                ++cnt;
            }
        }
        ans[s_idx] = {cnt, first};
    }
    return ans;
}

// ============================================================
// 2. Автомат Ахо-Корасика: построение O(M * 256), поиск O(n + occ)
// ============================================================
struct AhoCorasick {
    struct Node {
        int next[256];
        int link = 0;
        int exit_link = 0;
        vector<int> out;

        Node() {
            fill(begin(next), end(next), -1);
        }
    };

    vector<Node> trie;
    vector<size_t> sig_len;

    AhoCorasick() {
        trie.emplace_back();
    }

    void add_signature(const string& sig, int id) {
        if (sig_len.size() <= (size_t)id) sig_len.resize(id + 1, 0);
        sig_len[id] = sig.size();

        int v = 0;
        for (unsigned char ch : sig) {
            if (trie[v].next[ch] == -1) {
                trie[v].next[ch] = (int)trie.size();
                trie.emplace_back();
            }
            v = trie[v].next[ch];
        }
        trie[v].out.push_back(id);
    }

    void build() {
        queue<int> q;
        for (int c = 0; c < 256; ++c) {
            int u = trie[0].next[c];
            if (u != -1) {
                trie[u].link = 0;
                trie[u].exit_link = 0;
                q.push(u);
            } else {
                trie[0].next[c] = 0;
            }
        }

        while (!q.empty()) {
            int v = q.front();
            q.pop();

            int f = trie[v].link;
            trie[v].exit_link = trie[f].out.empty() ? trie[f].exit_link : f;

            for (int c = 0; c < 256; ++c) {
                int u = trie[v].next[c];
                if (u != -1) {
                    trie[u].link = trie[f].next[c];
                    q.push(u);
                } else {
                    trie[v].next[c] = trie[f].next[c];
                }
            }
        }
    }

    vector<MatchResult> search(const string& data, size_t num_sigs) const {
        vector<MatchResult> ans(num_sigs);
        int v = 0;

        for (size_t i = 0; i < data.size(); ++i) {
            unsigned char ch = (unsigned char)data[i];
            v = trie[v].next[ch];

            for (int cur = v; cur != 0; cur = trie[cur].exit_link) {
                for (int id : trie[cur].out) {
                    int64_t start_pos = (int64_t)i - (int64_t)sig_len[id] + 1;
                    if (ans[id].count == 0) {
                        ans[id].first_pos = start_pos;
                    }
                    ans[id].count++;
                }
            }
        }
        return ans;
    }
};

// ============================================================
// 3. Повышенный уровень: КМП (Кнута-Морриса-Пратта)
// ============================================================
static vector<int> prefix_function(const string& s) {
    size_t m = s.size();
    vector<int> pi(m, 0);
    for (size_t i = 1; i < m; ++i) {
        int j = pi[i - 1];
        while (j > 0 && s[i] != s[j]) j = pi[j - 1];
        if (s[i] == s[j]) ++j;
        pi[i] = j;
    }
    return pi;
}

// KMP для множества сигнатур.
// Если out_build_ms != nullptr — пишет туда суммарное время построения pi.
static vector<MatchResult> search_kmp(const vector<string>& sigs,
                                      const string& data,
                                      double* out_build_ms = nullptr) {
    vector<MatchResult> ans(sigs.size());
    const size_t n = data.size();

    // Фаза 1: построение pi-функций для всех сигнатур
    vector<vector<int>> pi_all(sigs.size());
    auto tb0 = Clock::now();
    for (size_t s = 0; s < sigs.size(); ++s) {
        pi_all[s] = prefix_function(sigs[s]);
    }
    auto tb1 = Clock::now();
    if (out_build_ms) {
        *out_build_ms = chrono::duration<double, milli>(tb1 - tb0).count();
    }

    // Фаза 2: поиск
    for (size_t s_idx = 0; s_idx < sigs.size(); ++s_idx) {
        const string& sig = sigs[s_idx];
        const size_t m = sig.size();
        if (m == 0 || m > n) continue;

        const vector<int>& pi = pi_all[s_idx];
        uint64_t cnt = 0;
        int64_t first = -1;
        size_t j = 0;

        for (size_t i = 0; i < n; ++i) {
            while (j > 0 && data[i] != sig[j]) {
                j = (size_t)pi[j - 1];
            }
            if (data[i] == sig[j]) ++j;
            if (j == m) {
                int64_t pos = (int64_t)i - (int64_t)m + 1;
                if (cnt == 0) first = pos;
                ++cnt;
                j = (size_t)pi[j - 1];
            }
        }
        ans[s_idx] = {cnt, first};
    }
    return ans;
}

// ============================================================
// Хелперы для генерации/сравнения
// ============================================================
static void write_input(const string& out,
                        const vector<string>& sigs,
                        const string& data) {
    ofstream f(out, ios::binary);
    if (!f) { cerr << "Не удалось открыть: " << out << "\n"; exit(1); }
    f << "SIGNATURES\n";
    for (const auto& s : sigs) f << s << "\n";
    f << "DATA\n" << data;
    f.close();
}

static void write_output(const string& out, const vector<MatchResult>& r) {
    ofstream f(out, ios::binary);
    if (!f) { cerr << "Не удалось открыть: " << out << "\n"; exit(1); }
    for (const auto& x : r) f << x.count << ' ' << x.first_pos << '\n';
    f.close();
}

static bool results_equal(const vector<MatchResult>& a,
                          const vector<MatchResult>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].count != b[i].count || a[i].first_pos != b[i].first_pos)
            return false;
    }
    return true;
}

// Генератор случайного входа с K сигнатурами и data длины size.
static void generate_random(const string& out,
                            size_t K, uint32_t seed, size_t size) {
    mt19937 rng(seed);
    const string alphabet = "abcdefgh";
    uniform_int_distribution<int> len_dist(4, 16);
    uniform_int_distribution<int> char_dist(0, (int)alphabet.size() - 1);

    auto rand_str = [&](size_t len) -> string {
        string s;
        s.reserve(len);
        for (size_t i = 0; i < len; ++i)
            s.push_back(alphabet[char_dist(rng)]);
        return s;
    };

    vector<string> sigs;
    sigs.reserve(K);
    for (size_t i = 0; i < K; ++i) {
        size_t len = (size_t)len_dist(rng);
        sigs.push_back(rand_str(len));
    }

    string data = rand_str(size);

    // Треть сигнатур встраиваем в data, чтобы были совпадения
    uniform_int_distribution<size_t> pos_dist(0, size > 0 ? size - 1 : 0);
    size_t embed = K / 3;
    for (size_t i = 0; i < embed; ++i) {
        const string& s = sigs[i];
        if (s.size() >= size) continue;
        size_t p = pos_dist(rng) % (size - s.size() + 1);
        data.replace(p, s.size(), s);
    }

    write_input(out, sigs, data);

    cerr << "Generated: " << out << "\n"
         << "  K      : " << K << "\n"
         << "  seed   : " << seed << "\n"
         << "  size   : " << size << " байт (data)\n"
         << "  sigs   : " << sigs.size() << " шт\n"
         << "  embed  : " << embed << " сигнатур встроено в data\n";
}

// ============================================================
// main
// ============================================================
int main(int argc, char** argv) {
    try {
        string method = "ac";
        size_t worst_n = 0;
        size_t gen_k = 0;
        size_t run_all_k = 0;
        uint32_t seed = 0;
        size_t size_default = 200000;
        vector<string> pos;

        for (int i = 1; i < argc; ++i) {
            string a = argv[i];
            if (a == "--method" && i + 1 < argc) {
                method = argv[++i];
            } else if (a == "--worst" && i + 1 < argc) {
                worst_n = (size_t)atoll(argv[++i]);
            } else if (a == "--gen" && i + 1 < argc) {
                gen_k = (size_t)atoll(argv[++i]);
            } else if (a == "--run-all" && i + 1 < argc) {
                run_all_k = (size_t)atoll(argv[++i]);
            } else if (a == "--seed" && i + 1 < argc) {
                seed = (uint32_t)strtoul(argv[++i], nullptr, 10);
            } else if (a == "--size" && i + 1 < argc) {
                size_default = (size_t)atoll(argv[++i]);
            } else if (!a.empty() && a[0] == '-') {
                cerr << "Неизвестный флаг: " << a << "\n";
                return 2;
            } else {
                pos.push_back(move(a));
            }
        }

        // ---- --worst N OUT: худший для naive вход ----
        if (worst_n > 0) {
            if (pos.size() != 1) {
                cerr << "Использование: solution --worst N OUT\n";
                return 2;
            }
            string sig(worst_n, 'a');
            sig.push_back('b');          // aaaa…aab
            string data(worst_n, 'a');   // aaaa…aa
            write_input(pos[0], {sig}, data);

            cerr << "Generated worst-case: " << pos[0] << "\n"
                 << "  sig  : " << (worst_n + 1) << " байт (a*" << worst_n << " + b)\n"
                 << "  data : " << worst_n << " байт (a*" << worst_n << ")\n"
                 << "  naive: O(N^2) ≈ " << (worst_n * (worst_n + 1) / 2) << " сравнений\n"
                 << "  kmp  : O(N)   ≈ " << (2 * worst_n) << " сравнений\n";
            return 0;
        }

        // ---- --gen K --seed S [--size N] OUT ----
        if (gen_k > 0) {
            if (pos.size() != 1) {
                cerr << "Использование: solution --gen K --seed S [--size N] OUT\n";
                return 2;
            }
            generate_random(pos[0], gen_k, seed, size_default);
            return 0;
        }

        // ---- --run-all K --seed S [--size N] DIR ----
        if (run_all_k > 0) {
            if (pos.size() != 1) {
                cerr << "Использование: solution --run-all K --seed S [--size N] DIR\n";
                return 2;
            }
            string dir = pos[0];
            fs::create_directories(dir);

            string in    = dir + "/gen.in";
            string o_n   = dir + "/naive.out";
            string o_ac  = dir + "/ac.out";
            string o_kmp = dir + "/kmp.out";

            generate_random(in, run_all_k, seed, size_default);

            // Читаем сгенерированный файл
            string raw;
            {
                ifstream fin(in, ios::binary);
                raw.assign((istreambuf_iterator<char>(fin)),
                           istreambuf_iterator<char>());
            }
            ParsedInput P = parse_input(raw);
            if (!P.ok) {
                cerr << "ERROR " << P.err_line << " bad_header (generated)\n";
                return 1;
            }

            // naive
            double t_naive;
            vector<MatchResult> r_n;
            {
                auto t0 = Clock::now();
                r_n = search_naive(P.sigs, P.data);
                t_naive = chrono::duration<double, milli>(Clock::now() - t0).count();
            }
            write_output(o_n, r_n);

            // ac
            double t_ac_build = 0.0, t_ac_search = 0.0;
            vector<MatchResult> r_ac;
            {
                auto tb0 = Clock::now();
                AhoCorasick ac;
                for (int i = 0; i < (int)P.sigs.size(); ++i)
                    ac.add_signature(P.sigs[i], i);
                ac.build();
                t_ac_build = chrono::duration<double, milli>(Clock::now() - tb0).count();

                auto ts0 = Clock::now();
                r_ac = ac.search(P.data, P.sigs.size());
                t_ac_search = chrono::duration<double, milli>(Clock::now() - ts0).count();
            }
            write_output(o_ac, r_ac);

            // kmp
            double t_kmp_build = 0.0;
            vector<MatchResult> r_kmp;
            double t_kmp_search;
            {
                auto t0 = Clock::now();
                r_kmp = search_kmp(P.sigs, P.data, &t_kmp_build);
                t_kmp_search = chrono::duration<double, milli>(Clock::now() - t0).count() - t_kmp_build;
            }
            write_output(o_kmp, r_kmp);

            bool same_na = results_equal(r_n, r_ac);
            bool same_nk = results_equal(r_n, r_kmp);

            cerr << fixed << setprecision(3)
                 << "=== run-all: K=" << run_all_k << " seed=" << seed
                 << " size=" << size_default << " ===\n"
                 << "naive : search " << t_naive << " ms\n"
                 << "ac    : build  " << t_ac_build << " ms | search "
                 << t_ac_search << " ms | total "
                 << (t_ac_build + t_ac_search) << " ms\n"
                 << "kmp   : build  " << t_kmp_build << " ms | search "
                 << t_kmp_search << " ms | total "
                 << (t_kmp_build + t_kmp_search) << " ms\n"
                 << "outputs equal: naive==ac " << (same_na ? "YES" : "NO")
                 << ", naive==kmp " << (same_nk ? "YES" : "NO") << "\n"
                 << "files: " << in << ", " << o_n << ", " << o_ac << ", " << o_kmp << "\n";
            return 0;
        }

        // ---- Обычный режим: --method naive|ac|kmp IN OUT ----
        if ((method != "naive" && method != "ac" && method != "kmp")
            || pos.size() != 2) {
            cerr << "Использование:\n"
                 << "  solution --method naive|ac|kmp IN OUT\n"
                 << "  solution --worst N OUT\n"
                 << "  solution --gen K --seed S [--size N] OUT\n"
                 << "  solution --run-all K --seed S [--size N] DIR\n";
            return 2;
        }

        // 1. Чтение
        auto t_read0 = Clock::now();
        ifstream fin(pos[0], ios::binary);
        if (!fin) {
            cerr << "Не удалось открыть входной файл: " << pos[0] << "\n";
            return 1;
        }
        string raw((istreambuf_iterator<char>(fin)), istreambuf_iterator<char>());
        fin.close();

        ofstream fout(pos[1], ios::binary);
        if (!fout) {
            cerr << "Не удалось открыть выходной файл: " << pos[1] << "\n";
            return 1;
        }

        ParsedInput parsed = parse_input(raw);
        auto t_read1 = Clock::now();

        if (!parsed.ok) {
            fout << "ERROR " << parsed.err_line << " bad_header\n";
            return 0;
        }

        // 2. Построение и поиск
        double build_ms = 0.0;
        double search_ms = 0.0;
        vector<MatchResult> results;

        if (method == "naive") {
            auto ts0 = Clock::now();
            results = search_naive(parsed.sigs, parsed.data);
            auto ts1 = Clock::now();
            search_ms = chrono::duration<double, milli>(ts1 - ts0).count();

        } else if (method == "ac") {
            auto tb0 = Clock::now();
            AhoCorasick ac;
            for (int i = 0; i < (int)parsed.sigs.size(); ++i)
                ac.add_signature(parsed.sigs[i], i);
            ac.build();
            auto tb1 = Clock::now();
            build_ms = chrono::duration<double, milli>(tb1 - tb0).count();

            auto ts0 = Clock::now();
            results = ac.search(parsed.data, parsed.sigs.size());
            auto ts1 = Clock::now();
            search_ms = chrono::duration<double, milli>(ts1 - ts0).count();

        } else {  // kmp
            double kmp_build = 0.0;
            auto ts0 = Clock::now();
            results = search_kmp(parsed.sigs, parsed.data, &kmp_build);
            auto ts1 = Clock::now();
            double total_search = chrono::duration<double, milli>(ts1 - ts0).count();
            build_ms  = kmp_build;
            search_ms = total_search - kmp_build;
        }

        // 3. Запись
        for (const auto& r : results) {
            fout << r.count << ' ' << r.first_pos << '\n';
        }
        fout.close();

        // 4. Замеры в stderr
        double read_ms = chrono::duration<double, milli>(t_read1 - t_read0).count();

        cerr << "----------------------------------------\n"
             << "Метод: " << method << "\n"
             << "Сигнатур: " << parsed.sigs.size()
             << " | Данных: " << parsed.data.size() << " байт\n"
             << fixed << setprecision(3)
             << "1. Чтение и разбор:   " << read_ms << " мс\n";

        if (method == "ac") {
            cerr << "2. Построение бора:   " << build_ms << " мс\n";
        } else if (method == "kmp") {
            cerr << "2. Построение pi:     " << build_ms << " мс\n";
        } else {
            cerr << "2. Построение:        " << build_ms << " мс  (не требуется)\n";
        }

        cerr << "3. Поиск сигнатур:    " << search_ms << " мс\n"
             << "TOTAL:                " << (read_ms + build_ms + search_ms) << " мс\n"
             << "----------------------------------------\n";

        return 0;

    } catch (const exception& e) {
        cerr << "Ошибка: " << e.what() << "\n";
        return 1;
    } catch (...) {
        cerr << "Неизвестная ошибка\n";
        return 1;
    }
}