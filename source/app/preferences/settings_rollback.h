// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace rme::app::preferences {

    /// Writes settings through `store` and remembers the value each key had before its first
    /// write, so RollBack() restores exactly what was changed. Store needs getInteger/setInteger,
    /// getFloat/setFloat and getString/setString taking a uint32_t key (Settings, or a test
    /// double). Since every write goes through here, no separate key list can miss a field.
    template <class Store>
    class SettingsRollback {
    public:
        explicit SettingsRollback(Store& store) :
            m_store(store)
        {
        }

        void Int(uint32_t key, int value)
        {
            if (!Contains(m_ints, key)) {
                m_ints.emplace_back(key, m_store.getInteger(key));
            }
            m_store.setInteger(key, value);
        }

        void Float(uint32_t key, float value)
        {
            if (!Contains(m_floats, key)) {
                m_floats.emplace_back(key, m_store.getFloat(key));
            }
            m_store.setFloat(key, value);
        }

        void String(uint32_t key, std::string value)
        {
            if (!Contains(m_strings, key)) {
                m_strings.emplace_back(key, m_store.getString(key));
            }
            m_store.setString(key, std::move(value));
        }

        /// Puts every written key back to its value before the first write.
        void RollBack()
        {
            for (const auto& [key, value] : m_ints) {
                m_store.setInteger(key, value);
            }
            for (const auto& [key, value] : m_floats) {
                m_store.setFloat(key, value);
            }
            for (const auto& [key, value] : m_strings) {
                m_store.setString(key, value);
            }
        }

        [[nodiscard]] size_t WrittenKeys() const noexcept
        {
            return m_ints.size() + m_floats.size() + m_strings.size();
        }

    private:
        template <class T>
        [[nodiscard]] static bool Contains(const std::vector<std::pair<uint32_t, T>>& saved, uint32_t key) noexcept
        {
            for (const auto& entry : saved) {
                if (entry.first == key) {
                    return true;
                }
            }
            return false;
        }

        Store& m_store;
        std::vector<std::pair<uint32_t, int>> m_ints;
        std::vector<std::pair<uint32_t, float>> m_floats;
        std::vector<std::pair<uint32_t, std::string>> m_strings;
    };

    /// Writes with `write(rollback)`, then persists with `save()`; when saving fails every written
    /// key is restored. Returns whether the save succeeded.
    template <class Store, class Write, class Save>
    [[nodiscard]] bool WriteAndSaveOrRollBack(Store& store, Write&& write, Save&& save)
    {
        SettingsRollback<Store> rollback(store);
        write(rollback);
        if (save()) {
            return true;
        }
        rollback.RollBack();
        return false;
    }

} // namespace rme::app::preferences
