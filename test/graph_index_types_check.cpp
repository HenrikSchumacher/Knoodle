// Regression coverage for independently chosen vertex and edge index types.
// Exercise both width directions, equal-width distinct C++ types, high degrees,
// high edge labels, and sparse graphs with more vertices than EInt can count.
// References use ordinary integer edge lists, reachability, and GF(2) rank;
// no expected answer is obtained from another graph-library method.

#include "../Knoodle.hpp"
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using Edges = std::vector<std::pair<int,int>>;
int checks = 0;

void Require(bool ok, const char * message)
{
    ++checks;
    if(!ok) { throw std::runtime_error(message); }
}

std::vector<int> Components(int n, const Edges & edges)
{
    std::vector<int> component(n,-1), queue;
    int count = 0;
    for(int root = 0; root < n; ++root)
    {
        if(component[root] >= 0) { continue; }
        queue = {root};
        component[root] = count;
        for(std::size_t k = 0; k < queue.size(); ++k)
        {
            for(auto [a,b] : edges)
            {
                if(b == queue[k]) { std::swap(a,b); }
                if(a == queue[k] && component[b] < 0)
                {
                    component[b] = count;
                    queue.push_back(b);
                }
            }
        }
        ++count;
    }
    return component;
}

template<class V, class E>
std::vector<V> Endpoints(const Edges & edges)
{
    std::vector<V> result;
    for(auto [a,b] : edges) { result.push_back(V(a)); result.push_back(V(b)); }
    return result;
}

template<class V, class E>
void CheckTopological(int n, const Edges & edges)
{
    auto endpoints = Endpoints<V,E>(edges);
    Knoodle::MultiDiGraph<V,E> g(n,endpoints.data(),edges.size());
    std::vector<int> levels(n,0);
    bool changed = false;
    // Independent difference-constraint relaxation. A change on the nth
    // sweep proves a positive-length cycle; otherwise these are longest paths.
    for(int sweep = 0; sweep < n; ++sweep)
    {
        changed = false;
        for(auto [a,b] : edges)
        {
            if(levels[b] < levels[a] + 1)
            {
                levels[b] = levels[a] + 1;
                changed = true;
            }
        }
        if(!changed) { break; }
    }
    const auto & rank = g.TopologicalOrdering();
    const auto & q = g.TopologicalNumbering();
    if(changed)
    {
        Require(q.Size() == 0 && rank.Size() == 0 && g.ProvenCyclicQ(),
                "Kahn must reject a directed cycle");
        return;
    }
    Require(q.Size() == n && rank.Size() == n && g.ProvenAcyclicQ(),
            "Kahn must include every DAG vertex exactly once");
    std::vector<int> seen(n,0);
    for(int v = 0; v < n; ++v)
    {
        Require(q[V(v)] == levels[v], "incorrect longest-path level");
        Require(rank[V(v)] >= 0 && rank[V(v)] < n, "rank outside vertex range");
        Require(++seen[rank[V(v)]] == 1, "duplicate topological rank");
    }
    for(auto [a,b] : edges)
    {
        Require(rank[V(a)] < rank[V(b)], "topological rank reverses an edge");
    }
}

template<auto direction, class G>
auto CheckDFS(const G & g, int n, const Edges & edges)
{
    using E = typename G::EInt;
    std::vector<int> discovered(n,0), pre(n,0), post(n,0), visited(edges.size(),0);
    std::vector<E> parents(n,G::UninitializedEdge);
    auto edge = [&](const auto & node)
    {
        if(node.de == G::UninitializedEdge) { return; }
        const auto [e,d] = G::FromDedge(node.de);
        Require(e >= 0 && std::size_t(e) < edges.size(), "DFS returned an invalid edge");
        Require(++visited[e] == 1, "DFS visited an edge more than once");
        const auto [a,b] = edges[e];
        Require(node.tail == (d ? a : b) && node.head == (d ? b : a),
                "DFS confused vertex labels with edge labels");
    };
    g.template DepthFirstSearch<direction>(
        [&](const auto & node)
        {
            Require(node.head >= 0 && node.head < n, "DFS vertex outside graph");
            Require(++discovered[node.head] == 1, "DFS discovered a vertex twice");
            parents[node.head] = node.de;
            edge(node);
        },
        edge,
        [&](const auto & node) { ++pre[node.head]; },
        [&](const auto & node) { ++post[node.head]; }
    );
    for(int v = 0; v < n; ++v)
    {
        Require(discovered[v] == 1 && pre[v] == 1 && post[v] == 1,
                "DFS did not visit every vertex exactly once");
    }
    for(int count : visited) { Require(count == 1, "DFS omitted an edge"); }
    return parents;
}

template<class V, class E>
void CheckGraph(int n, const Edges & edges)
{
    using G = Knoodle::MultiGraph<V,E>;
    static_assert(std::is_same_v<decltype(std::declval<G>().VertexDegree(V{})),E>);
    static_assert(std::is_same_v<decltype(std::declval<G>().VertexInDegrees()),typename G::EV_Vector_T>);
    static_assert(std::is_same_v<decltype(std::declval<G>().SpanningForestDedges()),typename G::EV_Vector_T>);
    auto endpoints = Endpoints<V,E>(edges);
    G g(n,endpoints.data(),edges.size());
    const auto component = Components(n,edges);
    const int count = n == 0 ? 0 : *std::max_element(component.begin(),component.end()) + 1;
    std::vector<int> in(n,0), out(n,0);
    for(auto [a,b] : edges) { ++out[a]; ++in[b]; }
    const auto indegrees = g.VertexInDegrees();
    const auto outdegrees = g.VertexOutDegrees();
    const auto degrees = g.VertexDegrees();
    Require(indegrees.Size() == n && outdegrees.Size() == n && degrees.Size() == n,
            "degree vector uses the wrong index type");
    for(int v = 0; v < n; ++v)
    {
        Require(indegrees[V(v)] == in[v] && g.VertexInDegree(V(v)) == in[v], "incorrect in-degree");
        Require(outdegrees[V(v)] == out[v] && g.VertexOutDegree(V(v)) == out[v], "incorrect out-degree");
        Require(degrees[V(v)] == in[v] + out[v] && g.VertexDegree(V(v)) == in[v] + out[v],
                "incorrect total degree (loops count twice)");
    }
    auto incidence = [&](const auto & matrix, bool incoming)
    {
        Require(matrix.RowCount() == n && std::size_t(matrix.ColCount()) == edges.size(),
                "incidence dimensions were truncated");
        std::vector<int> seen(edges.size(),0);
        for(int v = 0; v < n; ++v)
        {
            for(auto k = matrix.Outer(v); k < matrix.Outer(v+1); ++k)
            {
                auto e = matrix.Inner(k);
                Require(e >= 0 && std::size_t(e) < edges.size(), "incidence edge outside graph");
                Require((incoming ? edges[e].second : edges[e].first) == v, "incorrect incidence row");
                ++seen[e];
            }
        }
        for(int visits : seen) { Require(visits == 1, "incidence omitted or duplicated an edge"); }
    };
    incidence(g.InIncidenceMatrix(),true);
    incidence(g.OutIncidenceMatrix(),false);
    const auto & signed_incidence = g.OrientedIncidenceMatrix();
    Require(signed_incidence.RowCount() == n && std::size_t(signed_incidence.ColCount()) == edges.size(),
            "signed incidence dimensions were truncated");
    std::vector<int> incidence_visits(edges.size(),0);
    for(int v = 0; v < n; ++v)
    {
        for(auto k = signed_incidence.Outer(v); k < signed_incidence.Outer(v+1); ++k)
        {
            const auto e = signed_incidence.Inner(k);
            Require(e >= 0 && std::size_t(e) < edges.size(), "signed incidence edge outside graph");
            Require(edges[e].first == v || edges[e].second == v, "unrelated signed incidence entry");
            const int expected = int(edges[e].second == v) - int(edges[e].first == v);
            Require(signed_incidence.Values()[k] == expected, "incorrect signed incidence value");
            ++incidence_visits[e];
        }
    }
    for(std::size_t e = 0; e < edges.size(); ++e)
    {
        Require(incidence_visits[e] == (edges[e].first == edges[e].second ? 1 : 2),
                "signed incidence omitted or duplicated an endpoint");
    }

    const auto expected_parents = CheckDFS<G::InOut::Undirected>(g,n,edges);
    CheckDFS<G::InOut::In>(g,n,edges);
    CheckDFS<G::InOut::Out>(g,n,edges);
    const auto parents = g.SpanningForestDedges();
    const auto order = g.DFSEdgeOrdering();
    Require(parents.Size() == n, "forest parent vector has the wrong size");
    const auto roots = g.SpanningForestRoots();
    Require(roots.Size() == count, "forest omitted an isolated root");
    Require(std::size_t(order.Size()) == edges.size(), "edge ordering includes virtual root edges");
    std::vector<int> seen(edges.size(),0);
    for(auto e : order)
    {
        Require(e >= 0 && std::size_t(e) < edges.size(), "invalid forest edge label");
        Require(++seen[e] == 1, "duplicate forest edge label");
    }
    for(int v = 0; v < n; ++v)
    {
        Require(parents[V(v)] == expected_parents[v], "forest parent edge was truncated or miscached");
    }
    std::vector<int> seen_roots(n,0);
    for(auto v : roots)
    {
        Require(v >= 0 && v < n && parents[v] == G::UninitializedEdge, "invalid forest root");
        Require(++seen_roots[v] == 1, "duplicate forest root");
    }
    Require(g.VertexPreOrdering().Size() == n && g.VertexPostOrdering().Size() == n,
            "forest order omitted a vertex");

    const auto & vertices = g.ComponentVertexMatrix();
    const auto & labels = g.VertexComponentVector();
    const auto & edge_components = g.ComponentEdgeMatrix();
    Require(vertices.RowCount() == count && vertices.ColCount() == n,
            "vertex component matrix has incorrect dimensions");
    Require(labels.Size() == n, "vertex component vector has the wrong size");
    Require(edge_components.RowCount() == count && std::size_t(edge_components.ColCount()) == edges.size(),
            "edge component matrix has incorrect dimensions");
    std::fill(seen.begin(),seen.end(),0);
    std::vector<int> seen_vertices(n,0);
    for(int c = 0; c < count; ++c)
    {
        for(auto k = vertices.Outer(c); k < vertices.Outer(c+1); ++k)
        {
            const auto v = vertices.Inner(k);
            Require(v >= 0 && v < n && component[v] == c && labels[V(v)] == c,
                    "incorrect vertex component");
            Require(++seen_vertices[v] == 1, "vertex in multiple components");
        }
        for(auto k = edge_components.Outer(c); k < edge_components.Outer(c+1); ++k)
        {
            const auto e = edge_components.Inner(k);
            Require(e >= 0 && std::size_t(e) < edges.size(), "component edge label truncated");
            Require(component[edges[e].first] == c && component[edges[e].second] == c,
                    "edge assigned to incorrect component");
            Require(++seen[e] == 1, "edge in multiple components");
        }
    }
    for(int visits : seen) { Require(visits == 1, "component matrix omitted an edge"); }
    for(int visits : seen_vertices) { Require(visits == 1, "component matrix omitted a vertex"); }
    const auto & tree = g.SpanningTree();
    for(int v = 0; v < n; ++v)
    {
        int w = v, steps = 0;
        while(tree[V(w)] != G::UninitializedVertex)
        {
            const int parent = tree[V(w)];
            Require(parent >= 0 && parent < n && component[parent] == component[v], "invalid spanning-tree parent");
            Require(std::any_of(edges.begin(),edges.end(),[&](auto e)
                { return (e.first == parent && e.second == w) || (e.second == parent && e.first == w); }),
                "spanning-tree parent is not adjacent");
            Require(++steps < n, "spanning-tree parent cycle");
            w = parent;
        }
    }
    const auto & cycles = g.CycleMatrix();
    const int cycle_count = int(edges.size()) - n + count;
    Require(cycles.RowCount() == cycle_count && std::size_t(cycles.ColCount()) == edges.size(),
            "cycle-space dimension is incorrect");
    const std::size_t words = (edges.size()+63)/64;
    std::vector<std::vector<std::uint64_t>> basis(edges.size());
    int rank = 0;
    for(int c = 0; c < cycle_count; ++c)
    {
        std::vector<int> boundary(n,0);
        std::vector<std::uint64_t> bits(words,0);
        for(auto k = cycles.Outer(c); k < cycles.Outer(c+1); ++k)
        {
            const auto e = cycles.Inner(k);
            Require(e >= 0 && std::size_t(e) < edges.size(), "cycle edge label outside graph");
            const int sign = cycles.Values()[k];
            Require(sign == 1 || sign == -1, "invalid cycle orientation");
            boundary[edges[e].first] -= sign;
            boundary[edges[e].second] += sign;
            bits[e/64] ^= std::uint64_t(1) << (e%64);
        }
        for(int value : boundary) { Require(value == 0, "cycle has nonzero boundary"); }
        for(std::size_t e = 0; e < edges.size(); ++e)
        {
            if(!(bits[e/64] & (std::uint64_t(1) << (e%64)))) { continue; }
            if(basis[e].empty()) { basis[e] = std::move(bits); ++rank; break; }
            for(std::size_t w = e/64; w < words; ++w) { bits[w] ^= basis[e][w]; }
        }
    }
    Require(rank == cycle_count, "cycle rows are linearly dependent");
}

template<class V, class E>
void Suite()
{
    CheckGraph<V,E>(0,{});
    CheckGraph<V,E>(5,{});
    CheckGraph<V,E>(7,{{0,1},{0,1},{1,1},{1,2},{2,0},{3,4},{4,3},{6,6}});
    CheckTopological<V,E>(0,{});
    CheckTopological<V,E>(5,{});
    CheckTopological<V,E>(2,{{0,0}});
    CheckTopological<V,E>(3,{{0,1},{1,2},{2,0}});
    std::mt19937 rng(20261205);
    for(int trial = 0; trial < 25; ++trial)
    {
        const int n = 2 + rng()%9;
        std::vector<int> permutation(n);
        std::iota(permutation.begin(),permutation.end(),0);
        std::shuffle(permutation.begin(),permutation.end(),rng);
        Edges edges, dag;
        for(int e = 0; e < 20; ++e)
        {
            int a = rng()%n, b = rng()%n;
            edges.emplace_back(a,b);
            if(a == b) { continue; }
            if(a > b) { std::swap(a,b); }
            dag.emplace_back(permutation[a],permutation[b]);
        }
        CheckGraph<V,E>(n,edges);
        CheckTopological<V,E>(n,dag);
    }
}

} // namespace

int main()
{
    try
    {
        Suite<std::int32_t,std::int32_t>();
        Suite<std::int64_t,std::int64_t>();
        Suite<std::int32_t,std::int64_t>();
        Suite<std::int64_t,std::int32_t>();
        Suite<long,long long>();
        Suite<std::int8_t,std::int64_t>();
        Suite<std::int16_t,std::int8_t>();
        for(int m : {300,5000})
        {
            Edges parallel(m,{0,1});
            CheckTopological<std::int8_t,std::int64_t>(2,parallel);
            CheckGraph<std::int8_t,std::int64_t>(2,parallel);
        }
        CheckTopological<std::int16_t,std::int8_t>(300,{{0,299}});
        CheckGraph<std::int16_t,std::int8_t>(300,{{0,299}});
    }
    catch(const std::exception & e)
    {
        std::cerr << "FAIL: " << e.what() << '\n';
        std::cout << "graph_index_types_check: " << checks << " checks, 1 failed\n";
        return 1;
    }
    std::cout << "graph_index_types_check: " << checks << " checks, 0 failed\n";
    return 0;
}
