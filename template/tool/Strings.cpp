#include "Strings.h"

namespace __name__ {
namespace {

constexpr mkkit::Translation kKorean[] = {
    {"File", "파일"},
    {"Edit", "편집"},
    {"View", "보기"},
    {"Quit", "끝내기"},
    {"Undo", "실행 취소"},
    {"Redo", "다시 실행"},
    {"New item", "새 항목"},
    {"Delete item", "항목 삭제"},
    {"Search", "검색"},
    {"Search (%s)", "검색 (%s)"},
    {"Items", "항목 목록"},
    {"Item", "항목"},
    {"Name", "이름"},
    {"No items yet.", "아직 항목이 없어요."},
    {"Select or add an item.", "항목을 고르거나 추가하세요."},
    {"Added %s", "%s 추가"},
    {"Deleted %s", "%s 삭제"},
    {"Language", "언어"},
    {"Cannot save the language", "언어를 저장할 수 없어요"},
};

} // namespace

const mkkit::Strings kStrings(kKorean);

} // namespace __name__
