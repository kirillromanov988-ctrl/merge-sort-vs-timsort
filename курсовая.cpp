// ============================================================
//  Сравнение Merge Sort и Timsort
//  Компиляция: g++ -O2 -std=c++17 -o research main.cpp
// ============================================================
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#include <numeric>
#include <string>
#include <iomanip>
#include <cstdint>

using namespace std;
using Clock = chrono::high_resolution_clock;

// ---------- Счётчики операций ----------
static uint64_t g_comparisons = 0;
static uint64_t g_moves = 0;

static inline void resetMetrics() { g_comparisons = 0; g_moves = 0; }

// ============================================================
//  MERGE SORT
// ============================================================
static void merge(vector<int>& a, vector<int>& buf,
    int left, int mid, int right) {
    int i = left, j = mid + 1, k = left;

    while (i <= mid && j <= right) {
        ++g_comparisons;
        if (a[i] <= a[j]) buf[k++] = a[i++];
        else              buf[k++] = a[j++];
        ++g_moves;
    }
    while (i <= mid) { buf[k++] = a[i++]; ++g_moves; }
    while (j <= right) { buf[k++] = a[j++]; ++g_moves; }

    for (int t = left; t <= right; ++t) {
        a[t] = buf[t];
        ++g_moves;
    }
}

static void mergeSortRec(vector<int>& a, vector<int>& buf,
    int left, int right) {
    if (left >= right) return;
    int mid = left + (right - left) / 2;
    mergeSortRec(a, buf, left, mid);
    mergeSortRec(a, buf, mid + 1, right);

    ++g_comparisons;
    if (a[mid] <= a[mid + 1]) return;      // уже упорядочено
    merge(a, buf, left, mid, right);
}

static void mergeSort(vector<int>& a) {
    if (a.size() < 2) return;
    vector<int> buf(a.size());
    mergeSortRec(a, buf, 0, (int)a.size() - 1);
}

// ============================================================
//  TIMSORT (с выделением естественных runs)
// ============================================================
static const int RUN = 32;

static void mergeRuns(vector<int>& a, int left, int mid, int right) {
    vector<int> L(a.begin() + left, a.begin() + mid + 1);
    vector<int> R(a.begin() + mid + 1, a.begin() + right + 1);

    int i = 0, j = 0, k = left;
    while (i < (int)L.size() && j < (int)R.size()) {
        ++g_comparisons;
        if (L[i] <= R[j]) a[k++] = L[i++];
        else              a[k++] = R[j++];
        ++g_moves;
    }
    while (i < (int)L.size()) { a[k++] = L[i++]; ++g_moves; }
    while (j < (int)R.size()) { a[k++] = R[j++]; ++g_moves; }
}

static void timsort(vector<int>& a) {
    int n = (int)a.size();
    if (n < 2) return;

    // Стек для хранения информации о найденных runs: пары (начало, длина)
    struct Run { int base; int len; };
    vector<Run> runs;

    int i = 0;
    while (i < n) {
        int run_start = i;
        i++;

        // Если в массиве остался всего 1 элемент
        if (i == n) {
            runs.push_back({ run_start, 1 });
            break;
        }

        // Определяем, по возрастанию идет кусок или по убыванию
        ++g_comparisons;
        if (a[i - 1] <= a[i]) {
            // Возрастающий (неубывающий)
            while (i < n) {
                ++g_comparisons;
                if (a[i - 1] <= a[i]) i++;
                else break;
            }
        }
        else {
            // Строго убывающий — разворачиваем
            while (i < n) {
                ++g_comparisons;
                if (a[i - 1] > a[i]) i++;
                else break;
            }
            reverse(a.begin() + run_start, a.begin() + i);
            g_moves += (i - run_start); // учитываем перемещения при развороте
        }

        int run_len = i - run_start;

        // Если run слишком короткий (меньше RUN=32), добиваем его сортировкой вставками
        if (run_len < RUN) {
            int end = min(run_start + RUN, n); // расширяем до 32 или до конца массива

            // Сортируем вставками кусок от run_start до end
            for (int j = run_start + 1; j < end; ++j) {
                int key = a[j];
                int k = j - 1;
                while (k >= run_start) {
                    ++g_comparisons;
                    if (a[k] > key) {
                        a[k + 1] = a[k];
                        ++g_moves;
                        --k;
                    }
                    else break;
                }
                a[k + 1] = key;
                ++g_moves;
            }
            run_len = end - run_start; // обновляем длину run
            i = end;                   // сдвигаем общий указатель
        }

        runs.push_back({ run_start, run_len });
    }

    // ФАЗА 2: Слияние найденных runs (попарно, как в Merge Sort)
    while (runs.size() > 1) {
        vector<Run> next_runs;
        for (size_t r = 0; r + 1 < runs.size(); r += 2) {
            int left = runs[r].base;
            int mid = runs[r].base + runs[r].len - 1;
            int right = runs[r + 1].base + runs[r + 1].len - 1;

            mergeRuns(a, left, mid, right);
            next_runs.push_back({ left, runs[r].len + runs[r + 1].len });
        }

        // Если остался один непарный run, просто переносим его
        if (runs.size() % 2 != 0) {
            next_runs.push_back(runs.back());
        }
        runs = next_runs;
    }
}

// ============================================================
//  ГЕНЕРАЦИЯ ТЕСТОВЫХ ДАННЫХ
// ============================================================
enum class DataType { Random, Sorted, Reversed, NearlySorted };

static const char* typeName(DataType t) {
    switch (t) {
    case DataType::Random:       return "random";
    case DataType::Sorted:       return "sorted";
    case DataType::Reversed:     return "reversed";
    case DataType::NearlySorted: return "nearly_sorted";
    }
    return "?";
}

static vector<int> generate(int n, DataType type, mt19937& rng) {
    vector<int> a(n);
    iota(a.begin(), a.end(), 0);   // уникальные значения 0..n-1

    switch (type) {
    case DataType::Random:
        shuffle(a.begin(), a.end(), rng);
        break;
    case DataType::Sorted:
        break;
    case DataType::Reversed:
        reverse(a.begin(), a.end());
        break;
    case DataType::NearlySorted: {
        shuffle(a.begin(), a.end(), rng);
        sort(a.begin(), a.end());
        int swaps = n / 20;          // ~5% перестановок
        if (n > 1) {
            uniform_int_distribution<int> d(0, n - 2);
            for (int i = 0; i < swaps; ++i)
                swap(a[d(rng)], a[d(rng)]);
        }
        break;
    }
    }
    return a;
}

// ============================================================
//  ЗАМЕР
// ============================================================
struct Result {
    double   timeMs;
    uint64_t comparisons;
    uint64_t moves;
};

template <typename Fn>
static Result benchmark(const vector<int>& base, Fn algo, int runs) {
    double   totalMs = 0.0;
    uint64_t totalCmp = 0, totalMov = 0;
    vector<int> work;

    for (int r = 0; r < runs; ++r) {
        work = base;                 // копия — ВНЕ замера
        resetMetrics();
        auto t0 = Clock::now();
        algo(work);                  // <-- только целевая функция
        auto t1 = Clock::now();
        totalMs += chrono::duration<double, milli>(t1 - t0).count();
        totalCmp += g_comparisons;
        totalMov += g_moves;
    }
    return { totalMs / runs,
             (uint64_t)(totalCmp / runs),
             (uint64_t)(totalMov / runs) };
}

// ============================================================
//  MAIN
// ============================================================
int main() {
    const vector<int> sizes = { 100, 500, 1000, 5000, 10000 };
    const int numDatasets = 100;
    const int runsPerData = 5;
    const uint32_t baseSeed = 12345;

    const vector<DataType> types = {
        DataType::Random, DataType::Sorted,
        DataType::Reversed, DataType::NearlySorted
    };

    ofstream csv("results.csv");
    csv << "size;type;algorithm;time_ms;comparisons;moves\n";

    cout << fixed << setprecision(4);
    cout << "size;type;algorithm;time_ms;comparisons;moves\n";

    for (int n : sizes) {
        for (DataType dt : types) {
            double   sumMsMerge = 0, sumMsTim = 0;
            uint64_t sumCmpMerge = 0, sumCmpTim = 0;
            uint64_t sumMovMerge = 0, sumMovTim = 0;

            for (int d = 0; d < numDatasets; ++d) {
                mt19937 rng(baseSeed + d * 100003u + n * 31u + (unsigned)dt);
                auto base = generate(n, dt, rng);

                auto rm = benchmark(base, [](vector<int>& a) { mergeSort(a); }, runsPerData);
                auto rt = benchmark(base, [](vector<int>& a) { timsort(a);   }, runsPerData);

                sumMsMerge += rm.timeMs;   sumMsTim += rt.timeMs;
                sumCmpMerge += rm.comparisons; sumCmpTim += rt.comparisons;
                sumMovMerge += rm.moves;       sumMovTim += rt.moves;
            }

            auto emit = [&](const string& name,
                double ms, uint64_t cmp, uint64_t mov) {
                    ostringstream line;
                    line << n << ";" << typeName(dt) << ";" << name << ";"
                        << ms << ";" << cmp << ";" << mov << "\n";
                    cout << line.str();
                    csv << line.str();
                };
            emit("merge", sumMsMerge / numDatasets,
                sumCmpMerge / numDatasets,
                sumMovMerge / numDatasets);
            emit("timsort", sumMsTim / numDatasets,
                sumCmpTim / numDatasets,
                sumMovTim / numDatasets);
        }
    }

    csv.close();
    cout << "\nDone. Results -> results.csv\n";
    return 0;
}