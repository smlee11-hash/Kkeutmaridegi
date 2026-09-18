#include "RecordManager.h"
#include "Utf8Util.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <iomanip>

using namespace std;

// 멤버 변수를 사용하지 않는 보조함수
namespace 
{
   
    // 게임 기록이 저장 가능한 상태인지 검사
    bool validRecord(const GameRecord& record) 
    {
        // 게임결과 상태, 난이도 올바른지
        const bool resultOk = (record.result == GameResult::Win) ||
            (record.result == GameResult::Lose) || record.result == (GameResult::Aborted);
        const bool difficultyOk = (record.settings.difficulty == Difficulty::Easy) ||
            (record.settings.difficulty == Difficulty::Normal) ||
            (record.settings.difficulty == Difficulty::Hard);
        return resultOk && difficultyOk && record.score >= 0 && RecordManager::validName(record.name);
    }

    // 결과를 파일에 저장할 문자열로 변환
    const char* resultToken(GameResult result) 
    {
        if (result == GameResult::Win) 
            return "WIN";
        if (result == GameResult::Lose) 
            return "LOSE";
        return "ABORTED";
    }

    // ranking.txt의 한 줄을 읽어서 GameRecord 구조체 하나로 변환
    bool parseRecord(const string& line, GameRecord& record) 
    {
        // cin처럼 사용하게 해줌. -> istringstream
        istringstream input(line);
        string result, difficulty, extra; // 임시변수
        // 설정 임시변수 (한방단어, 우리말, 쿵쿵따)
        int oneShot = 0, korean = 0, three = 0;

        if (!(input >> quoted(record.name) >> record.score >> 
            difficulty >> result >> oneShot >> korean >> three))
            return false;

        if (input >> extra) // 이상한 문자열이 입력되면 false
            return false;

        if (result == "WIN")
            record.result = GameResult::Win;
        else if (result == "LOSE")
            record.result = GameResult::Lose;
        else if (result == "ABORTED") 
            record.result = GameResult::Aborted;
        else
            return false;

        if (difficulty == "EASY")
            record.settings.difficulty = Difficulty::Easy;
        else if (difficulty == "NORMAL")
            record.settings.difficulty = Difficulty::Normal;
        else if (difficulty == "HARD")
            record.settings.difficulty = Difficulty::Hard;
        else
            return false;

        //설정값은 0 아니면 1
        if ((oneShot != 0 && oneShot != 1) || 
            (korean != 0 && korean != 1) || (three != 0 && three != 1)) 
            return false;
        record.settings.allowOneShot = oneShot == 1;
        record.settings.koreanOnly = korean == 1;
        record.settings.threeSyllables = three == 1;
        return validRecord(record);
    }

    // 이미 존재하는 파일과 겹치지 않는 임시 파일 또는 백업 파일 이름 찾기
    filesystem::path unusedSibling(const filesystem::path& path, const string& suffix) 
    {
        for (int i = 0; i < 10000; ++i) 
        {
            auto candidate = path;
            candidate += suffix + to_string(i);
            error_code error;
            const bool exists = filesystem::exists(candidate, error);
            if (error) return {};
            if (!exists) return candidate;
        }
        return {};
    }
}

// 
LoadStatus RecordManager::loadRecords(const filesystem::path& path) 
{
    path_ = path;
    records_.clear();
    lastBackup_.clear();
    writable_ = false;
    loadStatus_ = LoadStatus::ReadError;

    // 파일 존재 확인
    error_code error;
    const bool exists = filesystem::exists(path_, error);


    if (error || path_.empty()) 
        return loadStatus_;

    // 파일이 없는 경우
    if (!exists) 
    {
        writable_ = true;
        return loadStatus_ = LoadStatus::NotFound;
    }
    if (!filesystem::is_regular_file(path_, error) || error)
        return loadStatus_;

    // 파일을 읽고 정상적인 파일인지 확인
    ifstream file(path_, ios::binary);
    if (!file)
        return loadStatus_;

    // 첫 줄 확인
    string line;
    if (!getline(file, line)) 
    {
        return loadStatus_ = file.bad() ? LoadStatus::ReadError : LoadStatus::InvalidFormat;
    }

    // BOM과 버전 검사
    if (line.compare(0, 3, "\xef\xbb\xbf") == 0) 
        line.erase(0, 3);
    if (Utf8Util::trimAscii(line) != "WORDCHAIN_RANKING_V2")
        return loadStatus_ = LoadStatus::InvalidFormat;


    // 기록을 한 줄씩 읽기
    vector<GameRecord> loaded;
    while (getline(file, line)) 
    {
        line = Utf8Util::trimAscii(line); // 앞뒤 공백 제거
        if (line.empty())  // 빈 줄 건너뛰기
            continue;
        GameRecord record;
        if (!parseRecord(line, record)) // 텍스트를 GameRecord로 변환
            return loadStatus_ = LoadStatus::InvalidFormat;
        loaded.push_back(record);  // 정상 기록이면 임시 변수에 추가
    }

    if (file.bad() || (!file.eof() && file.fail())) 
        return loadStatus_;
    records_.swap(loaded); // 정상적으로 읽은 기록을 실제 멤버 변수로
    writable_ = true; //안전하게 추가 저장 가능
    return loadStatus_ = LoadStatus::Ok; // 불러오기 성공
}

// 전달받은 전체기록을 실제 파일에 쓰는 함수
SaveStatus RecordManager::writeAll(const vector<GameRecord>& records) 
{
    if (path_.empty()) 
        return SaveStatus::WriteError;
    
    // 임시 파일 경로 만들기
    const auto temporary = unusedSibling(path_, ".tmp.");
    if (temporary.empty()) 
        return SaveStatus::WriteError;

    // 임시 파일 열기
    // 데이터를 바이트 그대로 + 기존 내용 있으면 비우고 처음부터 쓰기
    ofstream file(temporary, ios::binary | ios::trunc);
    if (!file) 
        return SaveStatus::WriteError;

    // 파일 형식과 기록 쓰기
    file << "WORDCHAIN_RANKING_V2\n";
    for (size_t i = 0; i < records.size(); i++) 
    {
        // 기록 한 줄 저장
        const GameRecord& record = records[i];
        string difficulty;

        if (record.settings.difficulty == Difficulty::Easy)
        {
            difficulty = "EASY";
        }
        else if (record.settings.difficulty == Difficulty::Normal)
        {
            difficulty = "NORMAL";
        }
        else
        {
            difficulty = "HARD";
        }
        file << quoted(record.name) << ' ' << record.score << ' '
            << difficulty
             << ' ' << resultToken(record.result)
             << ' ' << (record.settings.allowOneShot ? 1 : 0)
             << ' ' << (record.settings.koreanOnly ? 1 : 0)
             << ' ' << (record.settings.threeSyllables ? 1 : 0) << '\n';
    }

    // 파일 닫기와 저장 결과 확인
    file.close();

    error_code error;
    if (file.fail()) 
    {
        filesystem::remove(temporary, error);
        return SaveStatus::WriteError;
    }
    // 기존 기록을 먼저 지우지 않는다. 교체 실패 시 원본을 보존한다.
    filesystem::rename(temporary, path_, error);
    if (error)
    {
        error_code cleanupError;
        filesystem::remove(temporary, cleanupError);
        return SaveStatus::WriteError;
    }
    return SaveStatus::Ok;
}

SaveStatus RecordManager::saveResult(const GameRecord& record) 
{
    if (!writable_) 
        return SaveStatus::Blocked;
    if (!validRecord(record)) 
        return SaveStatus::InvalidRecord;
    vector<GameRecord> next = records_;
    next.push_back(record);

    const SaveStatus status = writeAll(next);
    if (status == SaveStatus::Ok) 
    {
        records_.swap(next);
        loadStatus_ = LoadStatus::Ok;
    }
    return status;
}

SaveStatus RecordManager::resetRecords()
{
    if (path_.empty()) 
        return SaveStatus::Blocked;
    error_code error;
    const bool exists = filesystem::exists(path_, error);

    if (error) // 파일이 존재하는지 확인하는 과정에서 오류가 났는지 검사
        return SaveStatus::WriteError;
    if (exists) 
    {
        if (!filesystem::is_regular_file(path_, error) || error)  // 일반 파일 확인 오류 검사
            return SaveStatus::WriteError;
        const auto backup = unusedSibling(path_, ".bak.");
        if (backup.empty()) 
            return SaveStatus::WriteError;
        filesystem::copy_file(path_, backup, filesystem::copy_options::none, error);
        if (error) // 백업 복사 오류 검사
            return SaveStatus::WriteError;
        lastBackup_ = backup;
    }
    const auto result = writeAll({}); // 기록 0개짜리 빈 목록
    if (result == SaveStatus::Ok) 
    {
        records_.clear();
        writable_ = true;
        loadStatus_ = LoadStatus::Ok;
    }
    return result;
}

// 아래 5개 함수는 getter(단순 조회함수) 
// 계산이나 처리를 하지 않고 멤버 변수의 현재값을 알려주기만 함.
const vector<GameRecord>& RecordManager::records() const { return records_; }
bool RecordManager::canSave() const { return writable_; }
LoadStatus RecordManager::loadStatus() const { return loadStatus_; }
const filesystem::path& RecordManager::path() const { return path_; }
const filesystem::path& RecordManager::lastBackupPath() const { return lastBackup_; }



bool RecordManager::validName(const string& name)
{
    // 빈 이름과 앞뒤 공백 검사
    if (Utf8Util::trimAscii(name) != name || name.empty())
    {
        return false;
    }

    // UTF-8 이름을 글자 단위로 변환
    vector<char32_t> letters;
    if (!Utf8Util::decode(name, letters) || letters.size() > 12)
    {
        return false;
    }
    // 허용된 문자 검사
    for (size_t i = 0; i < letters.size(); i++)
    {
        char32_t letter = letters[i];
        if (!Utf8Util::isHangul(letter) // 한글도 아니고
            && !(letter >= U'A' && letter <= U'Z') // 영어도 아니고
            && !(letter >= U'a' && letter <= U'z')
            && !(letter >= U'0' && letter <= U'9') // 숫자도 아니고
            && letter != U' ' // 공백도 아니고
            && letter != U'_') // 밑줄도 아니라면
        {
            return false;
        }
    }
    return true;
}

// records_에 들어있는 전체 게임 기록을 이용해 점수순 랭킹을 새로 만들어 반환
vector<RankingEntry> RecordManager::rankings() const
{
    // 결과 담을 벡터 생성
    vector<RankingEntry> result;
    for (size_t i = 0; i < records_.size(); i++)
    {
        const GameRecord& record = records_[i];
        if (record.result != GameResult::Aborted)
        {
            result.push_back({
                0,
                record.name,
                record.score,
                record.settings.difficulty
                });
        }
    }
    stable_sort(  // 점수 내림차순 정렬
        result.begin(),
        result.end(),
        [](const RankingEntry& a, const RankingEntry& b) 
        {
            return a.score > b.score;
        }
    );

    // 실제 등수 계산
    for (size_t i = 0; i < result.size(); ++i)
    {
        const bool sameScore =
            i > 0 && result[i].score == result[i - 1].score;
        if (sameScore)
        {
            result[i].rank =
                result[i - 1].rank;
        }
        else
            result[i].rank = i + 1;
    }
    return result; // 완성된 랭킹 반환
}

// 난이도별 랭킹함수 (오버로딩)
vector<RankingEntry> RecordManager::rankings(Difficulty difficulty) const
{
    // 전체 랭킹을 불러온다.
    const vector<RankingEntry> allRankings = rankings();
    // 선택한 난이도의 기록만 담는다.
    vector<RankingEntry> result;
    for (size_t i = 0; i < allRankings.size(); i++)
    {
        const RankingEntry& entry = allRankings[i];
        if (entry.difficulty == difficulty)
        {
            result.push_back(entry);
        }
    }
    // 선택한 난이도 안에서 등수를 다시 계산한다.
    for (size_t i = 0; i < result.size(); i++)
    {
        if (i > 0 && result[i].score == result[i - 1].score)
        {
            // 앞 사람과 점수가 같으면 같은 등수를 준다.
            result[i].rank = result[i - 1].rank;
        }
        else
        {
            // 점수가 다르면 현재 위치를 등수로 사용한다.
            result[i].rank = i + 1;
        }
    }
    return result;
}

