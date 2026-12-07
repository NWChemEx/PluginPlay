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
#include <initializer_list>
#include <pluginplay/types.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace pluginplay {

/** @brief Names a setting, or a node, of a CallGraph.
 *
 *  An address is a sequence of keys: the keys of the submodules on a path to a
 *  node, followed, for a setting, by the key of the setting on that node,
 *  *e.g.*, `{"J builder", "Threshold"}`. The string form joins the keys with
 *  `/`, *e.g.*, `"J builder/Threshold"`. A key that contains `/` can only be
 *  used with the sequence form.
 *
 *  An address matches every path from the root that ends with its keys, unless
 *  it is *anchored*, in which case the path must start at the root. The string
 *  form is anchored by a leading `/`, *e.g.*, `"/Loop/Diagonalizer"`. The
 *  address with no keys names the root.
 */
class Address {
public:
    /// Type of a key in the address
    using key_type = type::key;

    /// Type of the sequence of keys
    using key_list = std::vector<key_type>;

    /// The address of the root. No throw guarantee.
    Address() noexcept = default;

    /** @brief Makes an address from its string form.
     *
     *  @param[in] address The keys, separated by `/`, with a leading `/` if
     *                     the address is anchored at the root.
     *
     *  @throw std::invalid_argument if @p address has an empty key, *e.g.*,
     *                               `"a//b"`. Strong throw guarantee.
     */
    Address(const std::string& address) {
        std::size_t begin = 0;
        if(!address.empty() && address.front() == '/') {
            m_anchored_ = true;
            begin       = 1;
        }
        while(begin < address.size()) {
            auto end = address.find('/', begin);
            if(end == std::string::npos) end = address.size();
            if(end == begin)
                throw std::invalid_argument("Address \"" + address +
                                            "\" has an empty key");
            m_keys_.emplace_back(address.substr(begin, end - begin));
            begin = end + 1;
        }
        if(!address.empty() && address.back() == '/' && address.size() > 1)
            throw std::invalid_argument("Address \"" + address +
                                        "\" has an empty key");
    }

    /// Makes an address from its string form, see Address(std::string)
    Address(const char* address) : Address(std::string(address)) {}

    /** @brief Makes an address from its keys.
     *
     *  @param[in] keys The keys of the address.
     *  @param[in] anchored Whether the address starts at the root.
     *
     *  @throw std::bad_alloc if there is a problem copying @p keys. Strong
     *                        throw guarantee.
     */
    Address(key_list keys, bool anchored = false) :
      m_keys_(std::move(keys)), m_anchored_(anchored) {}

    /// Makes an address from its keys, *e.g.*, `{"J builder", "Threshold"}`
    Address(std::initializer_list<key_type> keys) : m_keys_(keys) {}

    /// The keys of *this. No throw guarantee.
    const key_list& keys() const noexcept { return m_keys_; }

    /// Must a path matching *this start at the root? No throw guarantee.
    bool anchored() const noexcept { return m_anchored_; }

    /// Does *this have no keys? No throw guarantee.
    bool empty() const noexcept { return m_keys_.empty(); }

    /** @brief The string form of *this.
     *
     *  @return The keys joined by `/`, with a leading `/` if *this is
     *          anchored.
     *
     *  @throw std::bad_alloc if there is a problem allocating the string.
     *                        Strong throw guarantee.
     */
    std::string to_string() const {
        std::string rv = m_anchored_ ? "/" : "";
        for(std::size_t i = 0; i < m_keys_.size(); ++i)
            rv += (i ? "/" : "") + m_keys_[i];
        return rv;
    }

    /// Do *this and @p rhs have the same keys and anchoring? No throw.
    bool operator==(const Address& rhs) const noexcept {
        return m_anchored_ == rhs.m_anchored_ && m_keys_ == rhs.m_keys_;
    }

    /// Do *this and @p rhs differ? No throw guarantee.
    bool operator!=(const Address& rhs) const noexcept {
        return !(*this == rhs);
    }

private:
    /// The keys of the address
    key_list m_keys_;

    /// Whether the address starts at the root
    bool m_anchored_ = false;
};

} // namespace pluginplay
