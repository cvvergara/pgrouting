/*PGR-GNU*****************************************************************
File: chinesePostman.hpp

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

#ifndef INCLUDE_CHINESE_CHINESEPOSTMAN_HPP_
#define INCLUDE_CHINESE_CHINESEPOSTMAN_HPP_
#pragma once

#include <algorithm>
#include <map>
#include <vector>
#include <utility>
#include <set>
#include <limits>
#include <stack>
#include <cstdint>

#include "max_flow/minCostMaxFlow.hpp"
#include "c_types/path_rt.h"
#include "cpp_common/base_graph.hpp"
#include "cpp_common/edge_t.hpp"
#include "c_types/flow_t.h"
#include "cpp_common/assert.hpp"
#include "cpp_common/identifiers.hpp"


namespace pgrouting {
namespace graph {

class PgrDirectedChPPGraph {
    using Graph = pgrouting::DirectedGraph;
    using V = Graph::V;
    using E = Graph::E;

 public:
     explicit PgrDirectedChPPGraph(const Graph&, int64_t);

     double DirectedChPP() const {
         return m_cost;
     }

     std::vector<Path_rt> GetPathEdges() const {
         return resultPath;
     }

      ~PgrDirectedChPPGraph();

      PgrDirectedChPPGraph(const PgrDirectedChPPGraph&) = delete;
      PgrDirectedChPPGraph& operator=(const PgrDirectedChPPGraph&) = delete;
      PgrDirectedChPPGraph(PgrDirectedChPPGraph&&) = delete;
      PgrDirectedChPPGraph& operator=(PgrDirectedChPPGraph&&) = delete;

 private:
     bool EulerCircuitDFS(V v);
     void BuildResultGraph();
     void BuildResultPath();
     void setPathEdges(const std::vector<Flow_t> &addedEdges);
     graph::PgrCostFlowGraph buildFlowGraph(const std::map<V, int> &deg);

     int64_t as_flow_id(V v) const { return static_cast<int64_t>(v); }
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

     /** (source, target) -> cheapest BGL edge descriptor;
      * Only the one with the lower cost is kept
      */
     std::map<std::pair<V, V>, E> edgeToIdx;

     /** BGL edge descriptors: originals and the ones traversed twice */
     std::vector<E> originalEdges;
     std::vector<E> resultEdges;

     /** vertex index -> indices into resultEdges */
     std::vector<std::vector<size_t>> resultGraph;
     Identifiers<size_t> edgeVisited;
     Identifiers<V> vertexVisited;

     std::stack<V> pathStack;
     std::vector<Path_rt> resultPath;
};

PgrDirectedChPPGraph::~PgrDirectedChPPGraph() {
    edgeToIdx.clear();
}

PgrDirectedChPPGraph::PgrDirectedChPPGraph(
        const Graph &graph,
        int64_t start_vertex) :
    m_graph(&graph),
    edgeToIdx(), originalEdges(),
    resultGraph(), edgeVisited(),
    vertexVisited(),
    pathStack(), resultPath() {
    pgassert(pathStack.empty());
    pgassert(originalEdges.empty());

    total_vertices = boost::num_vertices(graph.graph);
    startIndex = graph.has_vertex(start_vertex)? graph.get_V(start_vertex) : V{0};

    std::map<V, int> deg;
    auto es = boost::edges(graph.graph);
    for (auto eit = es.first; eit != es.second; ++eit) {
        E e = *eit;
        if (cost(e) <= 0) continue;

        totalCost += cost(e);
        originalEdges.push_back(e);

        deg[source(e)]++;
        deg[target(e)]--;

        auto current_edge(std::make_pair(source(e), target(e)));
        auto it = edgeToIdx.find(current_edge);
        if (it == edgeToIdx.end()) {
            edgeToIdx[current_edge] = e;
        } else if (cost(it->second) > cost(e)) {
            it->second = e;
        }
    }

    if (deg.empty()) {
        m_cost = -1;
        return;
    }

    pgassert(pathStack.empty());
    try {
        auto flowGraph = buildFlowGraph(deg);
        auto minAddedCost = flowGraph.MinCostMaxFlow();
        auto maxFlow = flowGraph.GetMaxFlow();
        m_cost = (maxFlow == totalDeg)? minAddedCost + totalCost : -1.0;
        setPathEdges(flowGraph.GetFlowEdges());
    } catch (...) {
        m_cost = -1;
        resultPath.clear();
    }
}

graph::PgrCostFlowGraph
PgrDirectedChPPGraph::buildFlowGraph(const std::map<V, int> &deg) {
    std::vector<CostFlow_t> flow_edges;
    std::set<int64_t> sources;
    std::set<int64_t> targets;

    /* Flow ids are original graph descriptors; auxiliary ids follow them.
     */
    int64_t superSource = static_cast<int64_t>(total_vertices);
    int64_t superTarget = superSource + 1;

    sources.insert(superSource);
    targets.insert(superTarget);

    flow_edges.reserve(originalEdges.size() + deg.size());

    /* Real graph edges become flow edges:
     * flow on one of them means that edge must be traversed twice.
     */
    for (const auto e : originalEdges) {
        CostFlow_t edge{};
        edge.edge_id = edge_id(e);
        edge.reverse_capacity = -1;
        edge.reverse_cost = -1.0;
        edge.source = as_flow_id(source(e));
        edge.target = as_flow_id(target(e));
        edge.capacity = (std::numeric_limits<int32_t>::max)();
        edge.cost = cost(e);
        flow_edges.push_back(edge);
    }

    /* Degree balance:
     * deficit vertices receive flow from superSource,
     * surplus vertices send flow to superTarget.
     * The capacities bound the flow to the total imbalance.
     */
    totalDeg = 0;
    for (const auto &d : deg) {
        int balance = d.second;
        if (balance == 0) continue;
        if (balance > 0) totalDeg += balance;

        CostFlow_t edge = {};
        edge.reverse_capacity = -1;
        edge.reverse_cost = -1.0;
        edge.cost = 0.0;
        edge.capacity = std::abs(balance);
        edge.edge_id = 0;
        if (balance > 0) {
            edge.source = as_flow_id(d.first);
            edge.target = superTarget;
        } else {
            edge.source = superSource;
            edge.target = as_flow_id(d.first);
        }
        flow_edges.push_back(edge);
    }

    return graph::PgrCostFlowGraph(flow_edges, sources, targets);
}


void
PgrDirectedChPPGraph::setPathEdges(const std::vector<Flow_t> &addedEdges) {
    pgassert(pathStack.empty());
    resultPath.clear();
    if (m_cost == -1) return;

    resultEdges = originalEdges;
    for (const auto &flow_t : addedEdges) {
        /* Balance edges use ids outside the original descriptor range. */
        if (flow_t.source < 0 || flow_t.target < 0
                || flow_t.source >= static_cast<int64_t>(total_vertices)
                || flow_t.target >= static_cast<int64_t>(total_vertices)) continue;

        auto current_edge(std::make_pair(
                static_cast<V>(flow_t.source),
                static_cast<V>(flow_t.target)));
        auto it = edgeToIdx.find(current_edge);
        if (it == edgeToIdx.end()) continue;
        E e = it->second;
        /* adding the extra traversals indicated by the flow */
        for (int64_t i = 0; i < flow_t.flow; ++i) resultEdges.push_back(e);
    }

    pgassert(pathStack.empty());
    BuildResultGraph();

    pgassert(pathStack.empty());
    pgassert(edgeVisited.empty());

    EulerCircuitDFS(startIndex);

    if (vertexVisited.size() != total_vertices) {
        resultPath.clear();
        return;
    }
    pgassert(!pathStack.empty());

    BuildResultPath();
}

void
PgrDirectedChPPGraph::BuildResultPath() {
    if (pathStack.empty()) return;
    pgassert(resultPath.empty());

    V preNode = pathStack.top();
    pathStack.pop();

    Path_rt newElement = {};
    while (!pathStack.empty()) {
        V nowNode = pathStack.top();
        pathStack.pop();

        auto it = edgeToIdx.find(std::make_pair(preNode, nowNode));
        if (it == edgeToIdx.end()) continue;
        E e = it->second;

        newElement.node = node_id(source(e));
        newElement.edge = edge_id(e);
        newElement.cost = cost(e);
        if (resultPath.empty()) {
            /* adding the first row because is a cycle */
            newElement.agg_cost = 0.0;
        } else {
            newElement.agg_cost = resultPath.back().agg_cost + resultPath.back().cost;
        }
        resultPath.push_back(newElement);
        preNode = nowNode;
    }
    newElement.node = node_id(preNode);
    newElement.edge = -1;
    newElement.cost = 0;
    if (resultPath.empty()) {
        newElement.agg_cost = 0.0;
    } else {
        newElement.agg_cost =
            resultPath.back().agg_cost + resultPath.back().cost;
    }
    resultPath.push_back(newElement);
}

// perform DFS approach to generate Euler circuit
// TODO(mg) find suitable API in BGL, maybe DfsVisitor will work.
// Implement DFS without BGL for now
bool
PgrDirectedChPPGraph::EulerCircuitDFS(V vertex) {
    for (const auto e : resultGraph[static_cast<size_t>(vertex)]) {
        if (!edgeVisited.has(e)) {
            edgeVisited += e;
            EulerCircuitDFS(target(resultEdges[e]));
        }
    }
    pathStack.push(vertex);
    vertexVisited += vertex;
    return true;
}

void
PgrDirectedChPPGraph::BuildResultGraph() {
    pgassert(resultGraph.empty());
    resultGraph.clear();
    resultGraph.resize(total_vertices);
    size_t e_id(0);
    for (const auto e : resultEdges) {
        resultGraph[static_cast<size_t>(source(e))].push_back(e_id);
        ++e_id;
    }
}


}  // namespace graph
}  // namespace pgrouting

#endif  // INCLUDE_CHINESE_CHINESEPOSTMAN_HPP_
