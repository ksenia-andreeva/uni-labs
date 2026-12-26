#pragma once
#include <string>
#include <vector>
#include <algorithm>

using namespace std;

enum class StringAlgo {
    NAIVE, // наивный O(n*m)
    KMP, // Кнут-Моррис-Пратт O(n+m)
    TRIE, // простой бор O(n)
};

inline string stringAlgoName(StringAlgo a) {
    switch (a) {
        case StringAlgo::NAIVE: return "наивный";
        case StringAlgo::KMP: return "Кнута-Морриса-Пратта";
        case StringAlgo::TRIE: return "бор (простой)";
    }
    return "?"; 
}

// НАИВНЫЙ АЛГОРИТМ O(n*m) 

inline vector<int> naiveSearch(const string& text, const string& pattern) {
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res;

    for (int i = 0; i + m <= n; ++i) {
        int j = 0;
        while (j < m && text[i + j] == pattern[j]) ++j;
        if (j == m) res.push_back(i);
    }
    return res;
}

// КНУТ-МОРРИС-ПРАТТ O(n+m) 

inline vector<int> buildPrefixFunction(const string& s) {
    vector<int> pi(s.size(), 0);
    for (int i = 1; i < (int)s.size(); ++i) {
        int j = pi[i - 1];
        while (j > 0 && s[i] != s[j]) j = pi[j - 1];
        if (s[i] == s[j]) ++j;
        pi[i] = j;
    }
    return pi;
}

inline vector<int> kmpSearch(const string& text, const string& pattern) {
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res;

    vector<int> pi = buildPrefixFunction(pattern);

    int j = 0;
    for (int i = 0; i < n; ++i) {
        while (j > 0 && text[i] != pattern[j]) j = pi[j - 1];
        if (text[i] == pattern[j]) ++j;
        if (j == m) {
            res.push_back(i - m + 1);
            j = pi[j - 1];
        }
    }
    return res;
}

// ПРОСТОЙ БОР O(n) 

inline vector<int> trieSearch(const string& text, const string& pattern) {
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res;

    struct SimpleNode {
        int next[256];
        bool terminal = false;
        SimpleNode() { fill(begin(next), end(next), -1); }
    };
    vector<SimpleNode> trie;
    trie.reserve(m + 1);
    trie.emplace_back();
    int node = 0;
    for (unsigned char c : pattern) {
        if (trie[node].next[c] == -1) {
            trie[node].next[c] = (int)trie.size();
            trie.emplace_back();
        }
        node = trie[node].next[c];
    }
    trie[node].terminal = true;

    for (int i = 0; i + m <= n; ++i) {
        int cur = 0;
        for (int j = i; j < n; ++j) {
            unsigned char c = (unsigned char)text[j];
            int nx = trie[cur].next[c];
            if (nx == -1) break;
            cur = nx;
            if (trie[cur].terminal) {
                res.push_back(i);
                break;
            }
        }
    }
    return res;
}

// ТОЧКА ВХОДА 

inline vector<int> searchByAlgo(const string& text, const string& pattern, StringAlgo algo) {
    switch (algo) {
        case StringAlgo::NAIVE: return naiveSearch(text, pattern);
        case StringAlgo::KMP: return kmpSearch(text, pattern);
        case StringAlgo::TRIE: return trieSearch(text, pattern);
    }
    return {};
}