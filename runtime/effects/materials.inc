// Trusted local assets only. Reject stale source/cache pairs before any render thread objects exist.
// Validate the nested single SPIR-V module envelope expected by LLGI, in addition to SDK parsing.
static bool materialPairs(const Pack &p) {
    namespace E = Effekseer;
    auto ends = [](const std::string &s, const char *x) {
        size_t n = strlen(x);
        return s.size() > n && !s.compare(s.size() - n, n, x);
    };
    for (const auto &item : p.files) {
        const auto &path = item.first;
        if (ends(path, ".efkmatd") && !p.files.count(path.substr(0, path.size() - 1))) return false;
        if (!ends(path, ".efkmat")) continue;
        auto it = p.files.find(path + "d");
        if (it == p.files.end()) return false;
        const auto &c = it->second;
        const auto &s = item.second;
        E::CompiledMaterial m;
        E::MaterialFile source;
        if (s.size() < 16 || c.size() < 32 || memcmp(&s[8], &c[8], 8) ||
            !source.Load(s.data(), int(s.size())) || !m.Load(c.data(), int(c.size())) ||
            m.GetOriginalData() != s || !m.GetHasValue(E::CompiledMaterialPlatformType::Vulkan))
            return false;
        auto bin = m.GetBinary(E::CompiledMaterialPlatformType::Vulkan);
        if (!bin) return false;
        auto check = [](const uint8_t *b, int size) {
            if (!b || size < 28 || size % 4) return false;
            uint32_t h[3]{};
            memcpy(h, b, 12);
            return h[0] == 1 && h[1] == unsigned(size - 8) && h[2] == 0x07230203;
        };
        using T = E::MaterialShaderType;
        for (auto t : {T::Standard, T::Model, T::Refraction, T::RefractionModel}) {
            if (!source.GetHasRefraction() && (t == T::Refraction || t == T::RefractionModel)) continue;
            if (!check(bin->GetVertexShaderData(t), bin->GetVertexShaderSize(t)) ||
                !check(bin->GetPixelShaderData(t), bin->GetPixelShaderSize(t)))
                return false;
        }
    }
    return true;
}
