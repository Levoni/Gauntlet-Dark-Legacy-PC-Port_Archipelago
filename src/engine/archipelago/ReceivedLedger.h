#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace gdl::archipelago {

/** One item the server sent: its id and its place in the slot's received-item list, from one. */
struct Receipt {
    int64_t itemId = 0;
    int64_t position = 0;
    /** The slot that owns the location the item was found at; -1 when not known. */
    int senderSlot = -1;
};

/** A receipt that passed the ledger and waits to be applied to the party. */
struct PendingItem {
    int64_t itemId = 0;
    /** A shard, realm unlock or level unlock: the flag is already set elsewhere, so only the
     * pickup card is left to show. */
    bool flagOnly = false;
    /** As Receipt::senderSlot. Kept (and saved) so the item's message can name the sender. */
    int senderSlot = -1;
    bool operator==(const PendingItem&) const = default;
};

/**
 * What has already been done with the items a multiworld sent. Tagged with the session
 * identity (seed + slot) it belongs to, shared by every save slot and new character, and
 * persisted next to the saves (see ArchipelagoClient). Game-thread only.
 *
 * A receipt is dropped when its position was already processed (the server replays the whole
 * list on every connection), and swallowed when the player already got that item through an
 * in-game pickup (the server echoes every own-world item back). Anything else becomes a
 * PendingItem for the party.
 */
class ReceivedLedger {
public:
    /** Binds the ledger to a session; clears everything when the session identity changes. */
    void bindSession(std::string seed, int slot);

    /** The player got one `itemId` from an own-world location in-game: expect one echo of it.
     * Flag items are ignored (their receipts only set flags). */
    void noteObtained(int64_t itemId);

    /** Classifies one receipt. True when it queued a PendingItem. */
    bool process(const Receipt& receipt);

    /** The queued items in receipt order; empties the queue. */
    std::vector<PendingItem> takePending();

    int64_t processed() const { return m_processed; }
    /** The slot the ledger is bound to; -1 before bindSession. */
    int slot() const { return m_slot; }
    int echoCount(int64_t itemId) const;

    /** Serializes the session identity, position, expected echoes and queue to JSON text. */
    std::string toJson() const;

    /** Replaces the state from JSON text, but only when the payload's session identity matches
     * the bound one. True when applied; false when rejected or unparseable (state untouched). */
    bool loadJson(const std::string& text);

private:
    std::string m_seed;
    int m_slot = -1;
    int64_t m_processed = 0;
    std::map<int64_t, int> m_echoes;
    std::vector<PendingItem> m_pending;
};

} // namespace gdl::archipelago
