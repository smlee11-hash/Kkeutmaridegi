#pragma once
#include "Settings.h"
#include <cstddef>
#include <string>

using namespace std;

// 승리, 패배, 중단 상태
enum class GameResult { None, Win, Lose, Aborted };

// 저장용 전체 기록
struct GameRecord {
    GameResult result = GameResult::None;
    int score = 0;
    Settings settings; // 난이도, 설정
    string name;
};

// 정렬 후 화면에 보여줄 간단한 결과
struct RankingEntry {
    size_t rank = 0;
    string name;
    int score = 0;
    Difficulty difficulty = Difficulty::Easy;
};

enum class LoadStatus { Ok, NotFound, InvalidFormat, ReadError };
enum class SaveStatus { Ok, WriteError, Blocked, InvalidRecord };

