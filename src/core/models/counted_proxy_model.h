#pragma once

#include <QSortFilterProxyModel>

#include <utility>

namespace Zalos::Core::Models {

class CountedProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    explicit CountedProxyModel(QObject* parent = nullptr);

    int count() const { return rowCount(); }

signals:
    void countChanged();

protected:
    virtual void syncCount();

    template <typename Update>
    void changeFilter(Update&& update) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        std::forward<Update>(update)();
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
        std::forward<Update>(update)();
        invalidateRowsFilter();
#endif
        syncCount();
    }

private:
    int m_count{0};
};

}
