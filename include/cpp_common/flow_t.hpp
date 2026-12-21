/*PGR-GNU*****************************************************************
File: flow_t.hpp

Copyright (c) 2026 pgRouting developers
Mail: project@pgrouting.org

------

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.

 ********************************************************************PGR-GNU*/
#ifndef INCLUDE_CPP_COMMON_FLOW_T_HPP_
#define INCLUDE_CPP_COMMON_FLOW_T_HPP_
#pragma once

#include <cstdint>

namespace pgrouting {

/** @brief C++ flow result, not part of the PostgreSQL C interface. */
struct Flow_t {
    int64_t edge{0};
    int64_t source{0};
    int64_t target{0};
    int64_t flow{0};
    int64_t residual_capacity{0};
    double cost{0.0};
    double agg_cost{0.0};
};

}  // namespace pgrouting

#endif  // INCLUDE_CPP_COMMON_FLOW_T_HPP_
