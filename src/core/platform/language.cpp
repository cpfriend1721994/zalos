#include "language.h"

namespace Zalos::Core::Platform {

Language& Language::instance() {
    static Language language;
    return language;
}

void Language::setEnglish(bool english) {
    if (m_english == english) return;
    m_english = english;
    emit changed();
}

}
