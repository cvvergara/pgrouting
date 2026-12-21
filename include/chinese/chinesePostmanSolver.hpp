/*PGR-GNU*****************************************************************
File: chinesePostmanSolver.hpp

Copyright (c) 2015-2026 pgRouting developers
Mail: project@pgrouting.org

Copyright (c) 2018 Maoguang Wang
Mail: xjtumg1007@gmail.com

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

#ifndef INCLUDE_CHINESE_CHINESEPOSTMANSOLVER_HPP_
#define INCLUDE_CHINESE_CHINESEPOSTMANSOLVER_HPP_
#pragma once

#include <map>
#include <vector>
#include <utility>
#include <limits>
#include <stack>
#include <cstdint>

#include "max_flow/minCostMaxFlow.hpp"
#include "c_types/path_rt.h"
#include "cpp_common/base_graph.hpp"
#include "cpp_common/flow_t.hpp"
#include "cpp_common/assert.hpp"
#include "cpp_common/identifiers.hpp"


namespace pgrouting {
namespace functions {

class ChinesePostmanSolver {
    using Graph = pgrouting::DirectedGraph;
    using V = Graph::V;
    using E = Graph::E;

 public:
     explicit ChinesePostmanSolver(const Graph&, int64_t);

     double DirectedChPP() const {
         return m_cost;
     }

     std::vector<Path_rt> GetPathEdges() const {
         return resultPath;
     }

      ~ChinesePostmanSolver() = default;

      ChinesePostmanSolver(const ChinesePostmanSolver&) = delete;
      ChinesePostmanSolver& operator=(const ChinesePostmanSolver&) = delete;
      ChinesePostmanSolver(ChinesePostmanSolver&&) = delete;
      ChinesePostmanSolver& operator=(ChinesePostmanSolver&&) = delete;

 private:
     bool EulerCircuitDFS(V v);
     void BuildResultGraph();
     void BuildResultPath();
     void setPathEdges(const std::vector<Flow_t> &addedEdges);
     pgrouting::graph::PgrCostFlowGraph buildFlowGraph(const std::map<V, int> &deg);

     int64_t as_flow_id(V descriptor) const { return static_cast<int64_t>(descriptor); }
     int64_t node_id(V v) const { return (*m_graph)[v].id; }
     double cost(E e) const { return (*m_graph)[e].cost; }
     int64_t edge_id(E e) const { return (*m_graph)[e].id; }
     V source(E e) const { return m_graph->source(e); }
     V target(E e) const { return m_graph->target(e); }

 private:
     const Graph *m_graph{nullptr};
     int64_t totalDeg{0};
     double totalCost{0};
     V startIndex{0};
     double m_cost{0};
     size_t total_vertices{0};

     /** BGL edge descriptors: originals and the ones traversed twice */
     std::vector<E> originalEdges;
     std::vector<E> resultEdges;

     /** vertex index -> indices into resultEdges */
     std::vector<std::vector<size_t>> resultGraph;
     Identifiers<size_t> edgeVisited;
     Identifiers<V> vertexVisited;

     /** edges of the Euler circuit in reverse circuit order */
     std::vector<E> circuitEdges;
     std::vector<Path_rt> resultPath;
};

std::vector<Path_rt>
chinesePostmanMinCost(pgrouting::DirectedGraph &digraph, int64_t vertex);

std::vector<Path_rt>
chinesePostman(pgrouting::DirectedGraph &digraph, int64_t vertex);

}  // namespace functions
}  // namespace pgrouting

#endif  // INCLUDE_CHINESE_CHINESEPOSTMANSOLVER_HPP_
