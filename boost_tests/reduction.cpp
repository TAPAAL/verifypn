/* Copyright (C) 2021 Peter G. Jensen <root@petergjoel.dk>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#define BOOST_TEST_MODULE reduction

#include <boost/test/unit_test.hpp>
#include <string>
#include <fstream>
#include <sstream>

#include "LTL/LTLSearch.h"
#include "utils.h"
#include "CTL/CTLResult.h"
#include "CTL/CTLEngine.h"

using namespace PetriEngine;
using namespace PetriEngine::Colored;
namespace utf = boost::unit_test;

BOOST_AUTO_TEST_CASE(DirectoryTest) {
    BOOST_REQUIRE(getenv("TEST_FILES"));
}

BOOST_AUTO_TEST_CASE(ruleD, * utf::timeout(60)) {

    std::set<size_t> qnums{0};
    std::vector<Reachability::ResultPrinter::Result> expected{
        Reachability::ResultPrinter::Satisfied};
    std::vector<Reachability::ResultPrinter::Result> results{
        Reachability::ResultPrinter::Unknown};

    auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/rule_D.pnml",
        "/models/rule_D.xml", qnums);
    std::vector<uint32_t> reds;
    std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
    contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
    builder.reduce(conditions, results, 1, false, net.get(), 10, reds);
    net.reset(builder.makePetriNet(false));
    contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);


    for (auto i : qnums) {
        std::vector<Reachability::ResultPrinter::Result> results{Reachability::ResultPrinter::Unknown};
        LTL::LTLSearch search(*net, conditions[i], LTL::BuchiOptimization::Low, LTL::APCompression::None);
        auto r = search.solve(false, 0, LTL::Algorithm::Tarjan,  LTL::LTLPartialOrder::None, Strategy::DFS, LTL::LTLHeuristic::DFS, true);
        auto result = r ? ResultPrinter::Satisfied : ResultPrinter::NotSatisfied;
        BOOST_REQUIRE_EQUAL(expected[i], result);
    }
}


BOOST_AUTO_TEST_CASE(ruleD2, * utf::timeout(60)) {

    std::set<size_t> qnums{15};
    std::vector<Reachability::ResultPrinter::Result> expected{
        Reachability::ResultPrinter::NotSatisfied};
    std::vector<Reachability::ResultPrinter::Result> results{
        Reachability::ResultPrinter::Unknown};

    auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/Referendum-PT-0015/model.pnml",
        "/models/Referendum-PT-0015/LTLCardinality.xml", qnums);
    std::vector<uint32_t> reds;
    std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
    contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
    builder.reduce(conditions, results, 1, false, net.get(), 10, reds);
    net.reset(builder.makePetriNet(false));
    contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);


    for (size_t i = 0; i < conditions.size(); ++i) {
        std::vector<Reachability::ResultPrinter::Result> results{Reachability::ResultPrinter::Unknown};
        LTL::LTLSearch search(*net, conditions.at(i), LTL::BuchiOptimization::Low, LTL::APCompression::None);
        auto r = search.solve(false, 0, LTL::Algorithm::Tarjan,  LTL::LTLPartialOrder::None, Strategy::DFS, LTL::LTLHeuristic::DFS, true);
        auto result = r ? ResultPrinter::Satisfied : ResultPrinter::NotSatisfied;
        BOOST_REQUIRE_EQUAL(expected[i], result);
        ++i;
    }
}

BOOST_AUTO_TEST_CASE(ruleD3, * utf::timeout(60)) {

    const std::set<size_t> qnums{0};
    const std::vector<Reachability::ResultPrinter::Result> expected{
        Reachability::ResultPrinter::NotSatisfied};
    for(size_t rmode : {0,1})
    {
        std::vector<Reachability::ResultPrinter::Result> results{
            Reachability::ResultPrinter::Unknown};

        auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/DiscoveryGPU-PT-15a/model.pnml",
            "/models/DiscoveryGPU-PT-15a/ruleDerr.xml", qnums);
        std::vector<uint32_t> reds;
        std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
        builder.reduce(conditions, results, rmode, false, net.get(), 10, reds);
        net.reset(builder.makePetriNet(false));
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);


        for (size_t i = 0; i < conditions.size(); ++i) {
            CTLResult cres(conditions[i].get());
            AsCTL v;
            Visitor::visit(v, conditions[i]);
            std::cerr << std::endl;
            auto p = PetriEngine::PQL::pushNegation(v._ctl_query);
            bool res = CTLSingleSolve(p.get(), net.get(), CTL::CZero, Strategy::DFS, false, cres);
            auto result = res ? ResultPrinter::Satisfied : ResultPrinter::NotSatisfied;
            BOOST_REQUIRE_EQUAL(expected[i], result);
            ++i;
        }
    }
}

// The query must be satisfied without reductions, with all reductions, and with rule B only
static void check_rule_b(const std::string& model) {
    for(int rmode : {0, 1, 3})
    {
        const std::set<size_t> qnums{0};
        std::vector<Reachability::ResultPrinter::Result> results{
            Reachability::ResultPrinter::Unknown};
        auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/" + model + ".pnml",
            "/models/" + model + ".xml", qnums);
        std::vector<uint32_t> reds;
        if(rmode == 3)
            reds.push_back(1); // rule B
        std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
        // Normalise the query first, otherwise it counts as loop sensitive and limits rule B
        AsCTL v;
        Visitor::visit(v, conditions[0]);
        conditions[0] = PetriEngine::PQL::pushNegation(v._ctl_query);
        builder.reduce(conditions, results, rmode, false, net.get(), 10, reds);
        net.reset(builder.makePetriNet(false));
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);

        CTLResult cres(conditions[0].get());
        BOOST_REQUIRE(CTLSingleSolve(conditions[0].get(), net.get(), CTL::CZero, Strategy::BFS, false, cres));
    }
}

// Tokens that are not enough to fire the consumer must stay when only some producers are removed
BOOST_AUTO_TEST_CASE(ruleBRemainingTokens, * utf::timeout(60)) {
    check_rule_b("rule_B_remaining_tokens");
}

// T adds tokens for two firings of C, but the other input of C only allows one
BOOST_AUTO_TEST_CASE(ruleBLimitedConsumer, * utf::timeout(60)) {
    check_rule_b("rule_B_limited_consumer");
}

// T must be able to empty A before there is a token in R, because A inhibits the transition that adds it
BOOST_AUTO_TEST_CASE(ruleBInhibitor, * utf::timeout(60)) {
    check_rule_b("rule_B_inhibitor");
}

// Reduce with a single rule, and count how often the transition is fired by the initial tokens and after T
static std::pair<size_t, size_t> trace_firings(const std::string& model, uint32_t rule, const std::string& transition) {
    const std::set<size_t> qnums{0};
    std::vector<Reachability::ResultPrinter::Result> results{
        Reachability::ResultPrinter::Unknown};
    auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/" + model + ".pnml",
        "/models/" + model + ".xml", qnums);
    std::vector<uint32_t> reds{rule};
    std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
    contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
    builder.saveInitialNet();
    builder.reduce(conditions, results, 3, true, net.get(), 10, reds);

    auto count = [&transition](const std::string& text) {
        const std::string firing = "<transition id=\"" + transition + "\"";
        size_t firings = 0;
        for(auto pos = text.find(firing); pos != std::string::npos; pos = text.find(firing, pos + 1))
            ++firings;
        return firings;
    };
    std::stringstream init, post;
    builder.getReducer()->initFire(init, nullptr);
    builder.getReducer()->postFire(post, "T", nullptr);
    return std::make_pair(count(init.str()), count(post.str()));
}

// C takes two tokens, there are four tokens initially and T adds four
BOOST_AUTO_TEST_CASE(ruleATraceFirings, * utf::timeout(60)) {
    auto [init, post] = trace_firings("rule_AB_trace_firings", 0, "C");
    BOOST_REQUIRE_EQUAL(2, init);
    BOOST_REQUIRE_EQUAL(2, post);
}

BOOST_AUTO_TEST_CASE(ruleBTraceFirings, * utf::timeout(60)) {
    auto [init, post] = trace_firings("rule_AB_trace_firings", 1, "C");
    BOOST_REQUIRE_EQUAL(2, init);
    BOOST_REQUIRE_EQUAL(2, post);
}

// C is merged into T but stays in the net, so the firings after C must not be repeated for T
BOOST_AUTO_TEST_CASE(ruleBPartialMergeTrace, * utf::timeout(60)) {
    for(const std::string transition : {"C", "F"})
    {
        auto [init, post] = trace_firings("rule_B_partial_merge_trace", 1, transition);
        BOOST_REQUIRE_EQUAL(0, init);
        BOOST_REQUIRE_EQUAL(1, post);
    }
}

// T adds 100 million tokens, storing the firings of C one by one would take seconds and gigabytes
BOOST_AUTO_TEST_CASE(ruleABLargeWeight, * utf::timeout(2)) {
    for(uint32_t rule : {0, 1})
    {
        const std::set<size_t> qnums{0};
        std::vector<Reachability::ResultPrinter::Result> results{
            Reachability::ResultPrinter::Unknown};
        auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/rule_AB_large_weight.pnml",
            "/models/rule_AB_large_weight.xml", qnums);
        std::vector<uint32_t> reds{rule};
        std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
        builder.saveInitialNet();
        builder.reduce(conditions, results, 3, true, net.get(), 10, reds);
        net.reset(builder.makePetriNet(false));
        BOOST_REQUIRE_EQUAL(3, net->numberOfTransitions()); // C is merged into T
    }
}

BOOST_AUTO_TEST_CASE(ruleGFail, * utf::timeout(60)) {

    const std::set<size_t> qnums{0};
    const std::vector<Reachability::ResultPrinter::Result> expected{
        Reachability::ResultPrinter::NotSatisfied};
    for(size_t rmode : {0,1})
    {
        std::vector<Reachability::ResultPrinter::Result> results{
            Reachability::ResultPrinter::Unknown};

        auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/Kanban-PT-02000/model.pnml",
            "/models/Kanban-PT-02000/errG.xml", qnums);
        std::vector<uint32_t> reds;
        std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
        conditions[0]->toString(std::cerr);
        std::cerr << std::endl;
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
        builder.reduce(conditions, results, rmode, false, net.get(), 10, reds);
        net.reset(builder.makePetriNet(false));
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);


        for (size_t i = 0; i < conditions.size(); ++i) {
            std::vector<Reachability::ResultPrinter::Result> results{Reachability::ResultPrinter::Unknown};
            LTL::LTLSearch search(*net, conditions.at(i), LTL::BuchiOptimization::Low, LTL::APCompression::None);
            auto r = search.solve(false, 0, LTL::Algorithm::Tarjan,  LTL::LTLPartialOrder::None, Strategy::DFS, LTL::LTLHeuristic::DFS, true);
            auto result = r ? ResultPrinter::Satisfied : ResultPrinter::NotSatisfied;
            BOOST_REQUIRE_EQUAL(expected[i], result);
            ++i;
        }
    }
}

// The query must be satisfied without reductions, with all reductions, and with rule S only,
// and the net must stay small
static void check_rule_s(const std::string& model, uint32_t max_transitions = 10) {
    for(int rmode : {0, 1, 3})
    {
        const std::set<size_t> qnums{0};
        std::vector<Reachability::ResultPrinter::Result> results{
            Reachability::ResultPrinter::Unknown};
        auto [conditions, builder, qstrings, trans_names, place_names] = load_builder("/models/" + model + ".pnml",
            "/models/" + model + ".xml", qnums);
        std::vector<uint32_t> reds;
        if(rmode == 3)
            reds.push_back(18); // rule S
        // As parsed, "E F" counts as loop sensitive, which disables the part of rule S tested here
        AsCTL v;
        Visitor::visit(v, conditions[0]);
        conditions[0] = PetriEngine::PQL::pushNegation(v._ctl_query);
        std::unique_ptr<PetriNet> net{builder.makePetriNet(false)};
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
        builder.reduce(conditions, results, rmode, false, net.get(), 10, reds);
        net.reset(builder.makePetriNet(false));
        contextAnalysis(false, trans_names, place_names, builder, net.get(), conditions);
        BOOST_REQUIRE_LE(net->numberOfTransitions(), max_transitions);

        CTLResult cres(conditions[0].get());
        BOOST_REQUIRE(CTLSingleSolve(conditions[0].get(), net.get(), CTL::CZero, Strategy::BFS, false, cres));
    }
}

// Adding transitions for the first producer may reallocate the transitions while the consumer is in use
BOOST_AUTO_TEST_CASE(ruleSTwoProducers, * utf::timeout(60)) {
    check_rule_s("rule_S_two_producers");
}

// Consuming only a part of the produced tokens must stay possible
BOOST_AUTO_TEST_CASE(ruleSPartialBatch, * utf::timeout(60)) {
    check_rule_s("rule_S_partial_batch");
}

// Two consumers may share the tokens of one batch
BOOST_AUTO_TEST_CASE(ruleSSharedBatch, * utf::timeout(60)) {
    check_rule_s("rule_S_shared_batch");
}

// One transition for each number of firings would expand this net to 10000 transitions
BOOST_AUTO_TEST_CASE(ruleSLargeBatch, * utf::timeout(60)) {
    check_rule_s("rule_S_large_batch", 3);
}
