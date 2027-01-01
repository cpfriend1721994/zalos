#pragma once

#include "models/conversation_model.h"
#include "offline/offline_store.h"

namespace Zalos::Core::Network {

class StoreBatch {
public:
    explicit StoreBatch(Offline::ZaloOfflineStore* store) : m_store(store && store->beginBatch() ? store : nullptr) {}
    ~StoreBatch() {
        if (m_store) m_store->endBatch();
    }
    Q_DISABLE_COPY_MOVE(StoreBatch)

private:
    Offline::ZaloOfflineStore* m_store;
};

class ConversationBatch {
public:
    explicit ConversationBatch(Models::ConversationModel* model, Offline::ZaloOfflineStore* store = nullptr)
        : m_store(store), m_model(model) {
        m_model->beginBatch();
    }
    ~ConversationBatch() { m_model->endBatch(); }
    Q_DISABLE_COPY_MOVE(ConversationBatch)

private:
    StoreBatch m_store;
    Models::ConversationModel* m_model;
};

}
