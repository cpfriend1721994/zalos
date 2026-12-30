#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQmlListProperty>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Models {

class PollVoterView : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString uid READ uid NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    Q_PROPERTY(QString avatar READ avatar NOTIFY changed FINAL)
    Q_PROPERTY(bool isMe READ isMe NOTIFY changed FINAL)

public:
    explicit PollVoterView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    QString uid() const { return m_uid; }
    QString name() const { return m_name; }
    QString avatar() const { return m_avatar; }
    bool isMe() const { return m_isMe; }

signals:
    void changed();

private:
    QString m_uid;
    QString m_name;
    QString m_avatar;
    bool m_isMe{false};
};

class PollOptionView : public QObject {
    Q_OBJECT
    Q_PROPERTY(qint64 optionId READ optionId NOTIFY changed FINAL)
    Q_PROPERTY(QString content READ content NOTIFY changed FINAL)
    Q_PROPERTY(int votes READ votes NOTIFY changed FINAL)
    Q_PROPERTY(bool voted READ voted NOTIFY changed FINAL)
    Q_PROPERTY(double weight READ weight NOTIFY changed FINAL)
    Q_PROPERTY(int percent READ percent NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Models::PollVoterView> voters READ voters NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList preview READ preview NOTIFY changed FINAL)

public:
    explicit PollOptionView(QObject* parent = nullptr);
    void apply(const QVariantMap& map);
    qint64 optionId() const { return m_optionId; }
    QString content() const { return m_content; }
    int votes() const { return m_votes; }
    bool voted() const { return m_voted; }
    double weight() const { return m_weight; }
    int percent() const { return m_percent; }
    QQmlListProperty<PollVoterView> voters();
    QVariantList preview() const { return m_preview; }
    const QList<PollVoterView*>& voterList() const { return m_voters; }

signals:
    void changed();

private:
    qint64 m_optionId{0};
    QString m_content;
    int m_votes{0};
    bool m_voted{false};
    double m_weight{0.0};
    int m_percent{0};
    QList<PollVoterView*> m_voters;
    QVariantList m_preview;
};

class PollView : public QObject {
    Q_OBJECT
    Q_PROPERTY(qint64 pollId READ pollId NOTIFY changed FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed FINAL)
    Q_PROPERTY(QString question READ question NOTIFY changed FINAL)
    Q_PROPERTY(bool closed READ closed NOTIFY changed FINAL)
    Q_PROPERTY(bool joined READ joined NOTIFY changed FINAL)
    Q_PROPERTY(bool expired READ expired NOTIFY changed FINAL)
    Q_PROPERTY(qint64 expiredTime READ expiredTime NOTIFY changed FINAL)
    Q_PROPERTY(qint64 createdTime READ createdTime NOTIFY changed FINAL)
    Q_PROPERTY(QString creatorName READ creatorName NOTIFY changed FINAL)
    Q_PROPERTY(bool creatorIsMe READ creatorIsMe NOTIFY changed FINAL)
    Q_PROPERTY(bool allowMultiChoices READ allowMultiChoices NOTIFY changed FINAL)
    Q_PROPERTY(bool allowAddNewOption READ allowAddNewOption NOTIFY changed FINAL)
    Q_PROPERTY(bool isAnonymous READ isAnonymous NOTIFY changed FINAL)
    Q_PROPERTY(bool isHideVotePreview READ isHideVotePreview NOTIFY changed FINAL)
    Q_PROPERTY(int voterCount READ voterCount NOTIFY changed FINAL)
    Q_PROPERTY(bool hideResults READ hideResults NOTIFY changed FINAL)
    Q_PROPERTY(bool canVote READ canVote NOTIFY changed FINAL)
    Q_PROPERTY(bool canAddOption READ canAddOption NOTIFY changed FINAL)
    Q_PROPERTY(bool canManage READ canManage NOTIFY changed FINAL)
    Q_PROPERTY(bool canViewVoters READ canViewVoters NOTIFY changed FINAL)
    Q_PROPERTY(QString lockReason READ lockReason NOTIFY changed FINAL)
    Q_PROPERTY(QString action READ action NOTIFY changed FINAL)
    Q_PROPERTY(QString settingsCardVi READ settingsCardVi NOTIFY changed FINAL)
    Q_PROPERTY(QString settingsCardEn READ settingsCardEn NOTIFY changed FINAL)
    Q_PROPERTY(QString settingsFullVi READ settingsFullVi NOTIFY changed FINAL)
    Q_PROPERTY(QString settingsFullEn READ settingsFullEn NOTIFY changed FINAL)
    Q_PROPERTY(QQmlListProperty<Zalos::Core::Models::PollOptionView> options READ options NOTIFY changed FINAL)

public:
    explicit PollView(QObject* parent = nullptr);
    void apply(qint64 pollId, const QVariantMap& map);
    qint64 pollId() const { return m_pollId; }
    bool loaded() const { return m_loaded; }
    QString question() const { return m_question; }
    bool closed() const { return m_closed; }
    bool joined() const { return m_joined; }
    bool expired() const { return m_expired; }
    qint64 expiredTime() const { return m_expiredTime; }
    qint64 createdTime() const { return m_createdTime; }
    QString creatorName() const { return m_creatorName; }
    bool creatorIsMe() const { return m_creatorIsMe; }
    bool allowMultiChoices() const { return m_allowMultiChoices; }
    bool allowAddNewOption() const { return m_allowAddNewOption; }
    bool isAnonymous() const { return m_isAnonymous; }
    bool isHideVotePreview() const { return m_isHideVotePreview; }
    int voterCount() const { return m_voterCount; }
    bool hideResults() const { return m_hideResults; }
    bool canVote() const { return m_canVote; }
    bool canAddOption() const { return m_canAddOption; }
    bool canManage() const { return m_canManage; }
    bool canViewVoters() const { return m_canViewVoters; }
    QString lockReason() const { return m_lockReason; }
    QString action() const { return m_action; }
    QString settingsCardVi() const { return m_settingsCardVi; }
    QString settingsCardEn() const { return m_settingsCardEn; }
    QString settingsFullVi() const { return m_settingsFullVi; }
    QString settingsFullEn() const { return m_settingsFullEn; }
    QQmlListProperty<PollOptionView> options();
    const QList<PollOptionView*>& optionList() const { return m_options; }
    QVariantList voterRows(bool english) const;

signals:
    void changed();

private:
    qint64 m_pollId{0};
    bool m_loaded{false};
    QString m_question;
    bool m_closed{false};
    bool m_joined{false};
    bool m_expired{false};
    qint64 m_expiredTime{0};
    qint64 m_createdTime{0};
    QString m_creatorName;
    bool m_creatorIsMe{false};
    bool m_allowMultiChoices{false};
    bool m_allowAddNewOption{false};
    bool m_isAnonymous{false};
    bool m_isHideVotePreview{false};
    int m_voterCount{0};
    bool m_hideResults{false};
    bool m_canVote{false};
    bool m_canAddOption{false};
    bool m_canManage{false};
    bool m_canViewVoters{false};
    QString m_lockReason;
    QString m_action;
    QString m_settingsCardVi;
    QString m_settingsCardEn;
    QString m_settingsFullVi;
    QString m_settingsFullEn;
    QList<PollOptionView*> m_options;
};

class PollVoterRowModel : public QAbstractListModel {
    Q_OBJECT

public:
    explicit PollVoterRowModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setRows(const QVariantList& rows);

private:
    QVariantList m_rows;
};

class PollVoteDraft : public QObject {
    Q_OBJECT
    Q_PROPERTY(Zalos::Core::Models::PollView* poll READ poll WRITE setPoll NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)
    Q_PROPERTY(bool hasChange READ hasChange NOTIFY changed FINAL)
    Q_PROPERTY(QStringList addedTexts READ addedTexts NOTIFY changed FINAL)
    Q_PROPERTY(QAbstractItemModel* voters READ voters CONSTANT FINAL)

public:
    explicit PollVoteDraft(QObject* parent = nullptr);
    PollView* poll() const { return m_poll.data(); }
    void setPoll(PollView* view);
    int revision() const { return m_revision; }
    bool hasChange() const;
    QStringList addedTexts() const { return m_addedTexts; }
    int addedCount() const { return static_cast<int>(m_addedTexts.size()); }
    QAbstractItemModel* voters() const { return m_voters; }
    Q_INVOKABLE bool isSelected(qint64 optionId) const;
    Q_INVOKABLE bool isAddedVoted(int index) const;
    Q_INVOKABLE void toggle(qint64 optionId);
    Q_INVOKABLE void toggleAdded(int index);
    Q_INVOKABLE bool isDuplicateOption(const QString& text) const;
    Q_INVOKABLE void addOption(const QString& text);
    Q_INVOKABLE void removeAdded(int index);
    Q_INVOKABLE bool canSubmit() const;
    Q_INVOKABLE QVariantList selectedIds() const;
    QVariantList addedVotes() const;
    void clearAdded();
    Q_INVOKABLE void markClean();
    Q_INVOKABLE void rebuildVoters(bool english);

signals:
    void changed();

private:
    bool canVote() const { return m_poll.data() && m_poll->canVote(); }
    bool multiChoice() const { return m_poll.data() && m_poll->allowMultiChoices(); }
    bool sameAsSaved() const;
    void syncFromPoll();
    void clearAddedVotes();
    void onPollChanged();
    void notifyChanged();

    QPointer<PollView> m_poll;
    QMetaObject::Connection m_pollConnection;
    PollVoterRowModel* m_voters{nullptr};
    QList<qint64> m_selected;
    QSet<qint64> m_selectedSet;
    QStringList m_addedTexts;
    QList<bool> m_addedVotes;
    bool m_dirty{false};
    int m_revision{0};
};

class PollCreateDraft : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList options READ options NOTIFY changed FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)
    Q_PROPERTY(bool multiChoice READ multiChoice WRITE setMultiChoice NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool allowAddOption READ allowAddOption WRITE setAllowAddOption NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool hideResults READ hideResults WRITE setHideResults NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool hideVoters READ hideVoters WRITE setHideVoters NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool pinToTop READ pinToTop WRITE setPinToTop NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int deadlineIndex READ deadlineIndex WRITE setDeadlineIndex NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool submitting READ submitting WRITE setSubmitting NOTIFY submittingChanged FINAL)

public:
    explicit PollCreateDraft(QObject* parent = nullptr);
    bool multiChoice() const { return m_settings.multiChoice; }
    void setMultiChoice(bool on) { change(m_settings.multiChoice, on); }
    bool allowAddOption() const { return m_settings.allowAddOption; }
    void setAllowAddOption(bool on) { change(m_settings.allowAddOption, on); }
    bool hideResults() const { return m_settings.hideResults; }
    void setHideResults(bool on) { change(m_settings.hideResults, on); }
    bool hideVoters() const { return m_settings.hideVoters; }
    void setHideVoters(bool on) { change(m_settings.hideVoters, on); }
    bool pinToTop() const { return m_settings.pinToTop; }
    void setPinToTop(bool on) { change(m_settings.pinToTop, on); }
    int deadlineIndex() const { return m_settings.deadlineIndex; }
    void setDeadlineIndex(int index) { change(m_settings.deadlineIndex, index); }
    bool submitting() const { return m_submitting; }
    void setSubmitting(bool submitting);
    QVariantMap requestSettings(qint64 nowMs) const;
    QStringList options() const { return m_options; }
    int count() const { return static_cast<int>(m_options.size()); }
    int revision() const { return m_revision; }
    Q_INVOKABLE QString optionAt(int index) const;
    Q_INVOKABLE void setOption(int index, const QString& text);
    Q_INVOKABLE void appendOption();
    Q_INVOKABLE void removeOption(int index);
    Q_INVOKABLE void reset();

signals:
    void changed();
    void settingsChanged();
    void submittingChanged();

private:
    struct Settings {
        bool multiChoice{true};
        bool allowAddOption{true};
        bool hideResults{false};
        bool hideVoters{false};
        bool pinToTop{false};
        int deadlineIndex{0};
    };

    template <typename T>
    void change(T& field, T value) {
        if (field == value) return;
        field = value;
        emit settingsChanged();
    }
    void notifyChanged();

    QStringList m_options;
    int m_revision{0};
    Settings m_settings;
    bool m_submitting{false};
};

}
