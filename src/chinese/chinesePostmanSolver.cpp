/*PGR-GNU*****************************************************************
File: chinesePostmanSolver.cpp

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

#include "chinese/chinesePostmanSolver.hpp"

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

namespace {

std::vector<std::vector<size_t>>
buildTraversalAdjacency(
        const pgrouting::DirectedGraph &graph,
        const std::vector<pgrouting::DirectedGraph::E> &traversalEdges) {
    std::vector<std::vector<size_t>> traversalAdjacency(boost::num_vertices(graph.graph));
    size_t e_id(0);
    for (const auto e : traversalEdges) {
        traversalAdjacency[graph.source(e)].push_back(e_id);
        ++e_id;
    }
    return traversalAdjacency;
}

}  // namespace

ChinesePostmanSolver::ChinesePostmanSolver(
        const Graph &graph,
        int64_t start_vertex) :
    m_graph(&graph),
    resultPath() {
    total_vertices = boost::num_vertices(graph.graph);
    startIndex = graph.has_vertex(start_vertex)? graph.get_V(start_vertex) : V{0};

    std::vector<E> flowIdToEdge;
    std::map<V, int> deg;
    auto es = boost::edges(graph.graph);
    for (auto eit = es.first; eit != es.second; ++eit) {
        E e = *eit;
        if (cost(e) <= 0) continue;

        totalCost += cost(e);
        flowIdToEdge.push_back(e);

        deg[source(e)]++;
        deg[target(e)]--;
    }

    if (deg.empty()) {
        m_cost = -1;
        return;
    }

    try {
        auto flowGraph = buildFlowGraph(deg, flowIdToEdge);
        auto minAddedCost = flowGraph.MinCostMaxFlow();
        auto maxFlow = flowGraph.GetMaxFlow();
        m_cost = (maxFlow == totalDeg)? minAddedCost + totalCost : -1.0;
        setPathEdges(flowGraph.GetFlowEdges(), flowIdToEdge);
    } catch (...) {
        m_cost = -1;
        resultPath.clear();
    }
}

pgrouting::graph::PgrCostFlowGraph
ChinesePostmanSolver::buildFlowGraph(
        const std::map<V, int> &deg,
        const std::vector<E> &flowIdToEdge) {
    std::vector<CostFlow_t> flow_edges;
    pgrouting::graph::PgrCostFlowGraph::FlowCapacities sources;
    pgrouting::graph::PgrCostFlowGraph::FlowCapacities targets;

    flow_edges.reserve(flowIdToEdge.size());

    /* Real graph edges become flow edges:
     * flow on one of them means that edge must be traversed twice.
     */
    for (const auto e : flowIdToEdge) {
        CostFlow_t edge{};
        /* The flow edge id is the index in flowIdToEdge, so the flow
         * results can be mapped back to the exact parallel edge.
         */
        edge.edge_id = static_cast<int64_t>(flow_edges.size());
        edge.reverse_capacity = -1;
        edge.reverse_cost = -1.0;
        edge.source = as_flow_id(source(e));
        edge.target = as_flow_id(target(e));
        edge.capacity = (std::numeric_limits<int32_t>::max)();
        edge.cost = cost(e);
        flow_edges.push_back(edge);
    }

    /* Degree balance:
     * deficit vertices are flow sources with capacity -balance,
     * surplus vertices are flow sinks with capacity balance.
     */
    totalDeg = 0;
    for (const auto &d : deg) {
        int balance = d.second;
        if (balance < 0) {
            sources[as_flow_id(d.first)] = -balance;
        } else if (balance > 0) {
            targets[as_flow_id(d.first)] = balance;
            totalDeg += balance;
        }
    }

    return pgrouting::graph::PgrCostFlowGraph(flow_edges, sources, targets);
}

void
ChinesePostmanSolver::setPathEdges(
        const std::vector<Flow_t> &addedEdges,
        const std::vector<E> &flowIdToEdge) {
    std::vector<E> traversalEdges = flowIdToEdge;
    std::vector<E> circuitEdges;
    Identifiers<size_t> edgeVisited;
    Identifiers<V> vertexVisited;
    resultPath.clear();
    if (m_cost == -1) return;

    for (const auto &flow_t : addedEdges) {
        /* GetFlowEdges already excludes the internal super source and sink.
         * The flow edge id is the index in flowIdToEdge.
         */
        pgassert(flow_t.edge >= 0);
        pgassert(static_cast<size_t>(flow_t.edge) < flowIdToEdge.size());
        E e = flowIdToEdge[static_cast<size_t>(flow_t.edge)];
        /* adding the extra traversals indicated by the flow */
        for (int64_t i = 0; i < flow_t.flow; ++i) traversalEdges.push_back(e);
    }

    auto traversalAdjacency = buildTraversalAdjacency(*m_graph, traversalEdges);

    EulerCircuitDFS(
            startIndex, traversalEdges, traversalAdjacency,
            circuitEdges, edgeVisited, vertexVisited);

    if (vertexVisited.size() != total_vertices) {
        resultPath.clear();
        return;
    }
    /* An Euler circuit must use every edge */
    if (edgeVisited.size() != traversalEdges.size()) {
        resultPath.clear();
        return;
    }
    pgassert(!circuitEdges.empty());

    BuildResultPath(circuitEdges);
}

void
ChinesePostmanSolver::BuildResultPath(const std::vector<E> &circuitEdges) {
    if (circuitEdges.empty()) return;
    pgassert(resultPath.empty());

    /* The DFS appends the edges on backtracking, so the circuit is the
     * reverse of that sequence.
     */
    V node = startIndex;
    int64_t start_vid = node_id(startIndex);
    Path_rt newElement = {};
    newElement.start_id = start_vid;
    newElement.end_id = start_vid;
    for (auto it = circuitEdges.rbegin(); it != circuitEdges.rend(); ++it) {
        E e = *it;

        newElement.node = node_id(node);
        newElement.edge = edge_id(e);
        newElement.cost = cost(e);
        if (resultPath.empty()) {
            /* adding the first row because is a cycle */
            newElement.agg_cost = 0.0;
        } else {
            newElement.agg_cost = resultPath.back().agg_cost + resultPath.back().cost;
        }
        resultPath.push_back(newElement);
        node = target(e);
    }
    newElement.node = node_id(node);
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
ChinesePostmanSolver::EulerCircuitDFS(
        V vertex,
        const std::vector<E> &traversalEdges,
        const std::vector<std::vector<size_t>> &traversalAdjacency,
        std::vector<E> &circuitEdges,
        Identifiers<size_t> &edgeVisited,
        Identifiers<V> &vertexVisited) {
    for (const auto e : traversalAdjacency[vertex]) {
        if (!edgeVisited.has(e)) {
            edgeVisited += e;
            EulerCircuitDFS(
                    target(traversalEdges[e]), traversalEdges, traversalAdjacency,
                    circuitEdges, edgeVisited, vertexVisited);
            circuitEdges.push_back(traversalEdges[e]);
        }
    }
    vertexVisited += vertex;
    return true;
}

std::vector<Path_rt>
chinesePostmanMinCost(pgrouting::DirectedGraph &digraph, int64_t vertex) {
    std::vector<Path_rt> results;
    pgrouting::functions::ChinesePostmanSolver fn(digraph, vertex);
    auto minCost = fn.DirectedChPP();
    if (minCost < 0.0) return results;
    Path_rt edge = {};
    edge.node = edge.edge = -1;
    edge.cost = edge.agg_cost = minCost;
    results.push_back(edge);
    return results;
}

std::vector<Path_rt>
chinesePostman(pgrouting::DirectedGraph &digraph, int64_t vertex) {
    pgrouting::functions::ChinesePostmanSolver fn(digraph, vertex);
    fn.DirectedChPP();
    return fn.GetPathEdges();
}

}  // namespace functions
}  // namespace pgrouting
