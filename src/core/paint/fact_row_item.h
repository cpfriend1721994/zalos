#pragma once

#include "drawn_item.h"
#include "platform/person_facts.h"

namespace Zalos::Core::Paint {

using Platform::PersonFacts;

class FactRowItem : public DrawnItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(FactRowItem)
    Q_PROPERTY(Zalos::Core::Platform::PersonFacts facts READ facts WRITE setFacts NOTIFY factsChanged FINAL)

public:
    explicit FactRowItem(QQuickItem* parent = nullptr);

    PersonFacts facts() const { return m_facts; }
    void setFacts(const PersonFacts& facts) { assign(m_facts, facts, &FactRowItem::factsChanged); }

signals:
    void factsChanged();

protected:
    void measure() override;
    Access access() const override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;

private:
    PersonFacts m_facts;
};

}
