/*
 * Copyright 2026 NWChemEx-Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once
#include <memory>
#include <pluginplay/call_graph/source.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

namespace pluginplay {

/** @brief The values a setting was given, and who gave them.
 *
 *  A setting is an input, a submodule binding, or a memoization flag of a
 *  module. Each source that set it contributes a value. The value of the
 *  setting is the value of the source with the highest precedence (see
 *  Source). The values that lose are kept, so a user can see what a value
 *  overrode.
 *
 *  Setting is a read-only view. The values are immutable and shared with the
 *  module they came from, so copying a Setting does not copy them.
 *
 *  @tparam T The type of the values, *e.g.*, ModuleInput for an input.
 */
template<typename T>
class Setting {
public:
    /// The type of the values
    using value_type = T;

    /// How the values are held
    using value_pointer = std::shared_ptr<const T>;

    /// A value and the source that set it
    struct Record {
        /// Who set the value
        Source source;

        /// The value
        value_pointer value;
    };

    /// The type of the list of records
    using record_list = std::vector<Record>;

    /** @brief Makes a setting from its records.
     *
     *  @param[in] records The values of the setting, from the highest
     *                     precedence to the lowest. Defaults to no values.
     *
     *  @throw None No throw guarantee.
     */
    explicit Setting(record_list records = {}) noexcept :
      m_records_(std::move(records)) {}

    /// Was the setting given a value? No throw guarantee.
    bool has_value() const noexcept { return !m_records_.empty(); }

    /** @brief The value of the setting.
     *
     *  @return The value of the source with the highest precedence.
     *
     *  @throw std::runtime_error if the setting has no value. Strong throw
     *                            guarantee.
     */
    const T& value() const { return *winner_().value; }

    /** @brief Who set the value of the setting.
     *
     *  @return The source of value().
     *
     *  @throw std::runtime_error if the setting has no value. Strong throw
     *                            guarantee.
     */
    const Source& source() const { return winner_().source; }

    /** @brief Every value of the setting.
     *
     *  @return The records, from the highest precedence to the lowest. The
     *          first record is the value of the setting, and the rest are the
     *          values it overrode.
     *
     *  @throw None No throw guarantee.
     */
    const record_list& records() const noexcept { return m_records_; }

private:
    /// The record which wins, or an error if there is none
    const Record& winner_() const {
        if(m_records_.empty())
            throw std::runtime_error("The setting has no value");
        return m_records_.front();
    }

    /// The records, from the highest precedence to the lowest
    record_list m_records_;
};

} // namespace pluginplay
