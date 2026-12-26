#pragma once
#include <vector>
#include <utility>   

using namespace std;

// Сортировка вставками, стабильная, O(n^2)
template<typename T, typename Cmp>
void insertionSort(vector<T>& a, Cmp cmp) {
    for (size_t i = 1; i < a.size(); ++i) {
        T key = a[i];
        long long j = (long long)i - 1;
        while (j >= 0 && cmp(key, a[j])) { 
            a[j + 1] = a[j];
            --j;
        }
        a[j + 1] = key;
    }
}

// Сортировка выбором, нестабильная, O(n^2)  
template<typename T, typename Cmp>
void selectionSort(vector<T>& a, Cmp cmp) {
    for (size_t i = 0; i + 1 < a.size(); ++i) {
        size_t m = i;
        for (size_t j = i + 1; j < a.size(); ++j)
            if (cmp(a[j], a[m])) m = j;
        if (m != i) swap(a[i], a[m]);
    }
}

// Быстрая сортировка (Ломуто, средний опорный), O(n log n) в среднем  
template<typename T, typename Cmp>
void quickSortRec(vector<T>& a, int left, int right, Cmp cmp) {
    while (left < right) {
        int mid = left + (right - left) / 2;
        swap(a[mid], a[right]); // средний — в конец
        const T pivot = a[right];
        int i = left - 1;
        for (int j = left; j < right; ++j) {
            // a[j] <= pivot  <=>  !(pivot < a[j])  <=>  !cmp(pivot, a[j])
            if (!cmp(pivot, a[j])) {
                ++i;
                swap(a[i], a[j]);
            }
        }
        swap(a[i + 1], a[right]);
        int p = i + 1;
        quickSortRec(a, left, p - 1, cmp);
        left = p + 1;
    }
}

template<typename T, typename Cmp>
void quickSort(vector<T>& a, Cmp cmp) {
    if (a.size() < 2) return;
    quickSortRec(a, 0, (int)a.size() - 1, cmp);
}

// Сортировка слиянием, стабильная, O(n log n) всегда  
template<typename T, typename Cmp>
void mergeHalves(vector<T>& a, int left, int mid, int right, vector<T>& buf, Cmp cmp) {
    int i = left, j = mid + 1, k = left;
    while (i <= mid && j <= right) { // при равенстве берётся из левой половины
        if (!cmp(a[j], a[i])) buf[k++] = a[i++];
        else buf[k++] = a[j++];
    }
    while (i <= mid)  buf[k++] = a[i++];
    while (j <= right) buf[k++] = a[j++];
    for (int t = left; t <= right; ++t) a[t] = buf[t];
}

template<typename T, typename Cmp>
void mergeSortRec(vector<T>& a, int left, int right, vector<T>& buf, Cmp cmp) {
    if (left >= right) return;
    int mid = left + (right - left) / 2;
    mergeSortRec(a, left, mid, buf, cmp);
    mergeSortRec(a, mid + 1, right, buf, cmp);
    mergeHalves(a, left, mid, right, buf, cmp);
}

template<typename T, typename Cmp>
void mergeSort(vector<T>& a, Cmp cmp) {
    if (a.size() < 2) return;
    vector<T> buf(a.size());
    mergeSortRec(a, 0, (int)a.size() - 1, buf, cmp);
}