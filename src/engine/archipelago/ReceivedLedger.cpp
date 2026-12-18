#include "engine/archipelago/ReceivedLedger.h"

#include <exception>
#include <utility>

#include <nlohmann/json.hpp>

#include "engine/archipelago/ProgressionItems.h"
#include "engine/core/Log.h"

namespace gdl::archipelago {

using Json = nlohmann::json;

void ReceivedLedger::bindSession(std::string seed, int slot) {
    if (seed != m_seed || slot != m_slot) {
        m_processed = 0;
        m_echoes.clear();
        m_pending.clear();
    }
    m_seed = std::move(seed);
    m_slot = slot;
}

void ReceivedLedger::noteObtained(int64_t itemId) {
    if (!isFlagItem(itemId)) {
        ++m_echoes[itemId];
    }
}

bool ReceivedLedger::process(const Receipt& receipt) {
    if (receipt.position <= m_processed) {
        return false; // replayed by the server on a (re)connection
    }
    m_processed = receipt.position;
    if (isFlagItem(receipt.itemId)) {
        m_pending.push_back({receipt.itemId, true, receipt.senderSlot});
        return true;
    }
    const auto echo = m_echoes.find(receipt.itemId);
    if (echo != m_echoes.end()) {
        if (--echo->second <= 0) {
            m_echoes.erase(echo);
        }
        return false; // the player already got this one in-game
    }
    m_pending.push_back({receipt.itemId, false, receipt.senderSlot});
    return true;
}

std::vector<PendingItem> ReceivedLedger::takePending() {
    return std::exchange(m_pending, {});
}

int ReceivedLedger::echoCount(int64_t itemId) const {
    const auto echo = m_echoes.find(itemId);
    return echo == m_echoes.end() ? 0 : echo->second;
}

std::string ReceivedLedger::toJson() const {
    Json root;
    root["seed"] = m_seed;
    root["slot"] = m_slot;
    root["processed"] = m_processed;
    Json echoes = Json::array();
    for (const auto& [item, count] : m_echoes) {
        echoes.push_back({{"item", item}, {"count", count}});
    }
    root["echoes"] = echoes;
    Json pending = Json::array();
    for (const PendingItem& entry : m_pending) {
        pending.push_back(
            {{"item", entry.itemId}, {"flagOnly", entry.flagOnly}, {"sender", entry.senderSlot}});
    }
    root["pending"] = pending;
    return root.dump(2) + "\n";
}

bool ReceivedLedger::loadJson(const std::string& text) {
    int64_t processed = 0;
    std::map<int64_t, int> echoes;
    std::vector<PendingItem> pending;
    try {
        const Json root = Json::parse(text);
        if (!root.is_object() || root.value("seed", std::string{}) != m_seed ||
            root.value("slot", -1) != m_slot) {
            return false; // another session's payload (expected, not an error)
        }
        processed = root.at("processed").get<int64_t>();
        for (const Json& entry : root.value("echoes", Json::array())) {
            const int count = entry.at("count").get<int>();
            if (count > 0) {
                echoes[entry.at("item").get<int64_t>()] = count;
            }
        }
        for (const Json& entry : root.value("pending", Json::array())) {
            // The sender only names the item's message: a missing or malformed one (a ledger
            // saved before senders were kept, or a damaged file) is unknown, never fatal.
            const auto sender = entry.find("sender");
            const int senderSlot =
                sender != entry.end() && sender->is_number_integer() ? sender->get<int>() : -1;
            pending.push_back(
                {entry.at("item").get<int64_t>(), entry.value("flagOnly", false), senderSlot});
        }
    } catch (const std::exception& e) {
        log::warn("Archipelago: received-items payload unparseable: {}", e.what());
        return false; // leave the existing state untouched
    }
    m_processed = processed;
    m_echoes = std::move(echoes);
    m_pending = std::move(pending);
    return true;
}

} // namespace gdl::archipelago
