// V18/U32 effects owner bookkeeping (included by mailbox.inc before clients.inc).
// F21 clients capture an opaque host tag at open() time (the native mod currently running on this thread);
// the host can count live owners, list their tags for compatibility.json resources.effects_owners, and revoke
// every owner tagged with a failed or unloaded mod without touching cooperating clients.
static void *(*ownerTagGetterFn)(void) = nullptr;
static void setEffectsOwnerTagGetter(void *(*getter)(void)) {
    ownerTagGetterFn = getter;
}
namespace relink_efk {
static int effectsOwnerCount() {
    auto &m = mail();
    std::lock_guard<std::mutex> l(m.mu);
    int n = 0;
    for (const auto &c : m.clients)
        if (c.token) ++n;
    return n;
}
static int effectsOwnerStateCount() {
    auto &m = mail();
    std::lock_guard<std::mutex> l(m.mu);
    int n = 0;
    for (const auto &c : m.clients)
        if (c.token) ++n;
    for (const auto &x : m.external)
        if (x.ticket) ++n;
    if (m.busy) ++n; // a staged job queued or being committed by the render side
    return n;
}
static int effectsOwnerSnapshot(void **tags, int max) {
    auto &m = mail();
    std::lock_guard<std::mutex> l(m.mu);
    struct Row {
        uint64_t token;
        void *tag;
    };
    std::array<Row, 8> rows{};
    size_t n = 0;
    for (const auto &c : m.clients)
        if (c.token) rows[n++] = {c.token, c.tag};
    std::sort(rows.begin(), rows.begin() + n, [](const Row &a, const Row &b) { return a.token < b.token; });
    if (tags && max > 0)
        for (size_t i = 0; i < n && i < (size_t)max; ++i) tags[i] = rows[i].tag;
    return (int)n;
}
// Close every owner opened under `tag`: stop its plays, cancel an in-flight staged route (the same
// cancellation hot22 applies when the owner client is gone), free the client slot. Committed F22 residents
// stay charged until the render side reclaims them after their last GPU use; other tags are untouched.
static int effectsOwnerRevokeTag(void *tag) {
    if (!tag) return -1;
    auto &m = mail();
    std::lock_guard<std::mutex> l(m.mu);
    int revoked = 0;
    for (auto &c : m.clients) {
        if (!c.token || c.tag != tag) continue;
        const uint64_t token = c.token;
        for (auto &s : m.slots)
            if (s.id && s.owner == token) s.stop = true;
        if (m.busy && m.job.ticket && m.job.owner == token) {
            m.job = Incoming{};
            m.busy = false;
        }
        c = Client{};
        ++revoked;
    }
    return revoked;
}
} // namespace relink_efk
static const RmEffectsOwnerOpsV1 effectsOwnerOps = {
    sizeof(RmEffectsOwnerOpsV1), 1, relink_efk::effectsOwnerCount, relink_efk::effectsOwnerStateCount,
    relink_efk::effectsOwnerRevokeTag, relink_efk::effectsOwnerSnapshot, setEffectsOwnerTagGetter};
static const bool effectsOwnerOpsInstalled = [] {
    rm_effects_owner_install(&effectsOwnerOps);
    return true;
}();
