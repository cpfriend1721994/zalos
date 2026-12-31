#pragma once

#include <QObject>
#include <QString>

namespace Zalos::Core::Platform {

class Language : public QObject {
    Q_OBJECT

public:
    static Language& instance();

    bool english() const { return m_english; }
    void setEnglish(bool english);
    QString pick(const char* vi, const char* en) const { return QString::fromUtf8(m_english ? en : vi); }

signals:
    void changed();

private:
    Language() = default;

    bool m_english{true};
};

inline QString L(const char* vi, const char* en) {
    return Language::instance().pick(vi, en);
}

struct PhrasePair {
    const char* vi;
    const char* en;

    QString now() const { return L(vi, en); }
};

}
