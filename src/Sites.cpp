// FollowerSafeFire - Friendly fire filter for Skyrim Special Edition
// Copyright (C) 2026 YukineLuna
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include <RE/Skyrim.h>
#include <Windows.h>
#include <detours/detours.h>
#include "Sites.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <span>
#include <stdexcept>

namespace
{
    using Address = std::uintptr_t;

    // CommonLib's direct ID lookup aborts the process for an absent ID.
    // Use its enumerable mapping once at startup so missing IDs are recoverable.
    struct Database
    {
        REL::Offset2ID entries;
        const REL::Module& module = REL::Module::get();

        Address lookup(REL::RelocationID key, REL::Segment::Name section = REL::Segment::textx) const
        {
            const auto id = key.id();
            const auto it = std::find_if(entries.begin(), entries.end(), [id](auto entry) { return entry.id == id; });
            const auto segment = module.segment(section);
            const auto size = section == REL::Segment::rdata ? 3 * sizeof(Address) : 1;
            if (it == entries.end() || segment.size() < size || it->offset < segment.offset() ||
                it->offset - segment.offset() > segment.size() - size) {
                throw std::runtime_error(std::format("ID {} missing or outside expected section", id));
            }
            return module.base() + it->offset;
        }

        // MSVC splits a function into contiguous unwind records. In particular,
        // the two StartCombat calls are both past the first record on SE and AE.
        std::span<const std::uint8_t> function(REL::RelocationID key) const
        {
            const auto start = lookup(key);
            const auto base = module.base();
            const auto rva = start - base;
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
            const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
            const std::span records{ reinterpret_cast<const RUNTIME_FUNCTION*>(base + dir.VirtualAddress),
                dir.Size / sizeof(RUNTIME_FUNCTION) };
            const auto first = std::ranges::lower_bound(records, rva, {}, &RUNTIME_FUNCTION::BeginAddress);
            if (first == records.end() || first->BeginAddress != rva) {
                throw std::runtime_error(std::format("No function boundary for ID {}", key.id()));
            }
            auto end = first->EndAddress;
            for (auto it = first + 1; it != records.end() && it->BeginAddress == end; ++it) {
                const auto* info = reinterpret_cast<const std::uint8_t*>(base + it->UnwindData);
                if (((info[0] >> 3) & UNW_FLAG_CHAININFO) == 0) break;
                // UNWIND_INFO has a 4-byte header, then an even number of 2-byte slots.
                const auto* parent = reinterpret_cast<const RUNTIME_FUNCTION*>(info + 4 + 4 * ((info[2] + 1) / 2));
                if (parent->BeginAddress < rva || parent->BeginAddress >= end) break;
                end = it->EndAddress;
            }
            const auto text = module.segment(REL::Segment::textx);
            if (end <= rva || end > text.offset() + text.size()) {
                throw std::runtime_error(std::format("Invalid function extent for ID {}", key.id()));
            }
            return { reinterpret_cast<const std::uint8_t*>(start), end - rva };
        }
    };

    // Decode from the entry, never treating E8/E9 in an operand as an instruction.
    // A null Detours destination measures one instruction without patching it.
    template <std::size_t Count>
    std::array<Address, Count> branches(const Database& db, REL::RelocationID caller, Address target, bool tail)
    {
        auto code = db.function(caller);
        std::array<Address, Count> sites{};
        std::size_t matches = 0;
        while (!code.empty()) {
            auto* p = const_cast<std::uint8_t*>(code.data());
            auto* next = static_cast<std::uint8_t*>(DetourCopyInstruction(nullptr, nullptr, p, nullptr, nullptr));
            const auto length = next ? static_cast<std::size_t>(next - p) : 0;
            if (!length || length > 15 || length > code.size()) {
                throw std::runtime_error(std::format("Invalid instruction in ID {}", caller.id()));
            }
            if (length == 5 && *p == (tail ? 0xE9 : 0xE8)) {
                std::int32_t displacement;
                std::memcpy(&displacement, p + 1, sizeof(displacement));
                if (reinterpret_cast<Address>(next) + displacement == target) {
                    if (matches == Count || (tail && code.size() != length)) {
                        throw std::runtime_error(std::format("Ambiguous or non-terminal branch in ID {}", caller.id()));
                    }
                    sites[matches++] = reinterpret_cast<Address>(p);
                }
            }
            code = code.subspan(length);
        }
        if (matches != Count) {
            throw std::runtime_error(std::format("ID {} expected {} matching {}, found {}", caller.id(),
                Count, tail ? "tail jump" : "calls", matches));
        }
        return sites;
    }
}

namespace safefire
{
    Sites locateSites()
    {
        const Database db;
        const auto startCombat = db.lookup(REL::RelocationID(37608, 38561));
        const auto finalize = db.lookup(REL::RelocationID(42845, 44017));
        const auto addTarget = db.lookup(REL::RelocationID(37832, 38786));
        const auto stats = db.lookup(REL::RelocationID(37342, 38291));
        const auto magicTable = [&](REL::RelocationID id) {
            const auto address = db.lookup(id, REL::Segment::rdata);
            const auto* slots = reinterpret_cast<const Address*>(address);
            if (slots[1] != addTarget || slots[2] != stats) {
                throw std::runtime_error(std::format("Unexpected MagicTarget slots in ID {}", id.id()));
            }
            return address;
        };
        const Sites sites{
            branches<2>(db, REL::RelocationID(36496, 37496), startCombat, false),
            branches<1>(db, REL::RelocationID(42832, 44001), finalize, true)[0],
            branches<1>(db, REL::RelocationID(42833, 44002), finalize, true)[0],
            branches<1>(db, REL::RelocationID(42835, 44004), finalize, true)[0],
            magicTable(REL::RelocationID(261401, 207894)),
            magicTable(REL::RelocationID(261920, 208048))
        };
        std::array addresses{ sites.commands[0], sites.commands[1], sites.melee, sites.projectile,
            sites.explosion, sites.character, sites.player };
        std::ranges::sort(addresses);
        if (std::ranges::adjacent_find(addresses) != addresses.end()) {
            throw std::runtime_error("Duplicate hook addresses");
        }
        return sites;
    }
}
