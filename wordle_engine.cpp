// wordle engine - interactive solver
// 4 fixed openers -> filter -> frequency rank -> top-N
// build: g++ -std=c++17 -O2 wordle_engine.cpp -o wordle_engine
// run:   ./wordle_engine [WordList.csv]
// created by 1petaflop

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

std::vector<std::string> loadWordList(const std::string& path) {
    std::vector<std::string> words;
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "  [ERROR] Cannot open word list: " << path << "\n";
        return words;
    }
    std::string line;
    while (std::getline(file, line)) {
        line.erase(std::remove_if(line.begin(), line.end(),
            [](unsigned char c) { return std::isspace(c); }), line.end());
        if (line.size() != 5) continue;
        for (char& c : line) c = (char)std::toupper((unsigned char)c);
        words.push_back(line);
    }
    return words;
}

// JUMPY | FLOCK | GRIND | WHEAT = 20 distinct letters
void printOpeners() {
    std::cout
        << "\n  Enter these guesses into Wordle first:\n\n"
        << "    1.  J, U, M, P, Y  \u2713\n"
        << "    2.  F, L, O, C, K  \u2713\n"
        << "    3.  G, R, I, N, D  \u2713\n"
        << "    4.  W, H, E, A, T  \u2713\n\n"
        << "  After all 4 openers, enter the results below.\n";
}

struct KnowledgeBase {
    char green[5] = {};  // '\0' = unknown
    // yellow: (letter, bad position 0-indexed). duplicates = need that many
    std::vector<std::pair<char, int>> yellow;
    std::set<char> gray;
};

// "R4T2E3A5" -> [(R,3), (T,1), (E,2), (A,4)]
std::vector<std::pair<char, int>> parseYellow(const std::string& input) {
    std::vector<std::pair<char, int>> result;
    std::string s = input;
    s.erase(std::remove_if(s.begin(), s.end(),
        [](unsigned char c) { return std::isspace(c); }), s.end());

    int i = 0;
    while (i < (int)s.size()) {
        if (!std::isalpha((unsigned char)s[i])) { ++i; continue; }
        char letter = (char)std::toupper((unsigned char)s[i++]);

        std::string digits;
        while (i < (int)s.size() && std::isdigit((unsigned char)s[i]))
            digits += s[i++];

        if (digits.empty()) continue;
        int pos = std::stoi(digits) - 1;
        if (pos < 0 || pos > 4) {
            std::cout << "  [!] " << letter << " — position "
                      << (pos + 1) << " out of range, skipped.\n";
            continue;
        }
        result.push_back({letter, pos});
    }
    return result;
}

static void applyGreenPattern(KnowledgeBase& kb, const std::string& raw) {
    std::string pat = raw;
    pat.erase(std::remove_if(pat.begin(), pat.end(),
        [](unsigned char c) { return std::isspace(c); }), pat.end());
    for (int i = 0; i < 5 && i < (int)pat.size(); ++i) {
        char c = (char)std::toupper((unsigned char)pat[i]);
        if (c != '.') kb.green[i] = c;
    }
}

KnowledgeBase collectOpenerFeedback() {
    KnowledgeBase kb;

    std::cout
        << "\n  \u2500\u2500 GREEN  (correct letter, correct position) \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n"
        << "  Pattern: letter where confirmed, '.' elsewhere.\n"
        << "  Example:  .r..d  \u2192  R at pos 2, D at pos 5\n"
        << "\n  > ";
    std::string pat; std::getline(std::cin, pat);
    applyGreenPattern(kb, pat);

    std::cout
        << "\n  \u2500\u2500 YELLOW  (letter + position it appeared at) \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n"
        << "  Format: letter immediately followed by position (1-5).\n"
        << "  Example:  R4T2E3  \u2192  R not at 4, T not at 2, E not at 3\n"
        << "\n  > ";
    std::string ys; std::getline(std::cin, ys);
    auto yellows = parseYellow(ys);
    for (auto& [letter, pos] : yellows) {
        kb.yellow.push_back({letter, pos});
        std::cout << "  \u2713 " << letter << " (not at pos " << (pos + 1) << ")\n";
    }

    const std::string OPENERS = "JUMPYFLOCKGRINDWHEAT";
    std::set<char> confirmed;
    for (int i = 0; i < 5; ++i)
        if (kb.green[i]) confirmed.insert(kb.green[i]);
    for (auto& [letter, pos] : kb.yellow)
        confirmed.insert(letter);
    for (char c : OPENERS)
        if (!confirmed.count(c)) kb.gray.insert(c);

    return kb;
}

void collectGuess5Feedback(KnowledgeBase& kb) {
    std::cout
        << "\n  \u2500\u2500 GREEN  (re-enter full 5-char pattern, include prior greens) \u2500\u2500\n"
        << "\n  > ";
    std::string pat; std::getline(std::cin, pat);
    applyGreenPattern(kb, pat);

    std::cout
        << "\n  \u2500\u2500 YELLOW from guess 5  (e.g. R4T2, or Enter if none) \u2500\u2500\u2500\u2500\u2500\u2500\n"
        << "\n  > ";
    std::string ys; std::getline(std::cin, ys);
    auto yellows = parseYellow(ys);
    for (auto& [letter, pos] : yellows) {
        kb.yellow.push_back({letter, pos});
        std::cout << "  \u2713 " << letter << " (not at pos " << (pos + 1) << ")\n";
    }

    std::cout
        << "\n  \u2500\u2500 GRAY from guess 5  (gray letters from that word, or Enter) \u2500\u2500\n"
        << "\n  > ";
    std::string gs; std::getline(std::cin, gs);
    for (char c : gs)
        if (std::isalpha((unsigned char)c))
            kb.gray.insert((char)std::toupper((unsigned char)c));
}

static std::map<char, int> buildMinRequired(const KnowledgeBase& kb) {
    std::map<char, int> minReq;
    for (int i = 0; i < 5; ++i)
        if (kb.green[i]) minReq[kb.green[i]]++;
    for (auto& [letter, pos] : kb.yellow)
        minReq[letter]++;
    return minReq;
}

static bool wordMatches(const std::string& word,
                        const KnowledgeBase& kb,
                        const std::map<char, int>& minReq) {
    for (int i = 0; i < 5; ++i)
        if (kb.green[i] && word[i] != kb.green[i]) return false;

    for (auto& [letter, badPos] : kb.yellow)
        if (word[badPos] == letter) return false;

    for (auto& [letter, minCnt] : minReq) {
        int cnt = (int)std::count(word.begin(), word.end(), letter);
        if (cnt < minCnt) return false;
    }

    for (char g : kb.gray) {
        int cnt       = (int)std::count(word.begin(), word.end(), g);
        auto it       = minReq.find(g);
        int confirmed = (it != minReq.end()) ? it->second : 0;
        if (cnt > confirmed) return false;
    }

    return true;
}

std::vector<std::string> filterCandidates(
    const std::vector<std::string>& words, const KnowledgeBase& kb)
{
    auto minReq = buildMinRequired(kb);
    std::vector<std::string> result;
    for (auto& w : words)
        if (wordMatches(w, kb, minReq)) result.push_back(w);
    return result;
}

// score = sum of how often each letter shows up at that position in the pool
struct ScoredWord {
    std::string word;
    int         score;
};

std::vector<ScoredWord> rankCandidates(const std::vector<std::string>& candidates) {
    int freq[5][26] = {};
    for (auto& w : candidates)
        for (int i = 0; i < 5; ++i)
            freq[i][w[i] - 'A']++;

    std::vector<ScoredWord> scored;
    scored.reserve(candidates.size());
    for (auto& w : candidates) {
        int s = 0;
        for (int i = 0; i < 5; ++i) s += freq[i][w[i] - 'A'];
        scored.push_back({w, s});
    }

    std::sort(scored.begin(), scored.end(),
        [](const ScoredWord& a, const ScoredWord& b) {
            return a.score > b.score;
        });
    return scored;
}

void printRanked(const std::vector<ScoredWord>& ranked, const char* label) {
    constexpr int MAX_SHOW = 15;
    std::cout
        << "\n  \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n"
        << "   " << label << "\n"
        << "  \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n";

    int show = std::min((int)ranked.size(), MAX_SHOW);
    for (int i = 0; i < show; ++i) {
        std::cout << "   " << std::setw(2) << (i + 1) << ".  "
                  << ranked[i].word
                  << "   (score: " << ranked[i].score << ")\n";
    }
    if ((int)ranked.size() > MAX_SHOW)
        std::cout << "       \u2026 and " << (ranked.size() - MAX_SHOW) << " more.\n";

    std::cout
        << "  \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n";
}

int main(int argc, char* argv[]) {

    std::cout <<
        "\n"
        "  \u2554\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2557\n"
        "  \u2551        === WORDLE ENGINE ===         \u2551\n"
        "  \u255a\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u255d\n";

    std::string wordListPath = (argc > 1) ? argv[1] : "WordList.csv";
    auto allWords = loadWordList(wordListPath);
    if (allWords.empty()) {
        std::cerr << "  [ERROR] Word list empty or could not be read.\n\n";
        return 1;
    }
    std::cout << "\n  Loaded " << allWords.size()
              << " words from \"" << wordListPath << "\".\n";

    printOpeners();
    std::cout << "  \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n";

    auto kb = collectOpenerFeedback();

    auto candidates = filterCandidates(allWords, kb);
    std::cout << "\n  " << candidates.size()
              << " candidate(s) remaining after filtering.\n";

    if (candidates.empty()) {
        std::cout << "\n  [!] No words match. Check your green / yellow input.\n\n";
        std::cout << "  Created by 1petaflop\n\n";
        return 0;
    }

    printRanked(rankCandidates(candidates), "Ranked suggestions  (use for guess 5):");

    std::cout << "\n  Enter guess 5 result for turn 6 suggestion,\n"
              << "  or type 'q' + Enter to quit.\n"
              << "\n  > ";
    std::string choice; std::getline(std::cin, choice);
    choice.erase(std::remove_if(choice.begin(), choice.end(),
        [](unsigned char c){ return std::isspace(c); }), choice.end());

    if (!choice.empty() && (choice[0] == 'q' || choice[0] == 'Q')) {
        std::cout << "\n  Created by 1petaflop\n\n";
        return 0;
    }

    // if they typed a green pattern here, use it; otherwise collectGuess5Feedback asks again
    applyGreenPattern(kb, choice);

    collectGuess5Feedback(kb);

    candidates = filterCandidates(allWords, kb);
    std::cout << "\n  " << candidates.size()
              << " candidate(s) remaining after filtering.\n";

    if (candidates.empty()) {
        std::cout << "\n  [!] No words match. Check your input.\n\n";
    } else {
        printRanked(rankCandidates(candidates), "Best guess for turn 6:");
    }

    std::cout << "\n  Created by 1petaflop\n\n";
    return 0;
}
