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

#define BOOST_TEST_MODULE color

#include <boost/test/unit_test.hpp>
#include <string>
#include <fstream>
#include <sstream>
#include <set>
#include <vector>
#include <map>

#include "utils.h"
#include "PetriEngine/Colored/PnmlWriter.h"

using namespace PetriEngine;
using namespace PetriEngine::Colored;
namespace utf = boost::unit_test;

namespace {
std::unique_ptr<ColoredPetriNetBuilder> parseGuard(const std::string& guard, shared_string_set& strings) {
    std::stringstream model;
    model << R"(<pnml><net id="guard" type="http://www.pnml.org/version-2009/grammar/symmetricnet">
<declaration><structure><declarations>
<namedsort id="A" name="A"><finiteintrange start="0" end="2"/></namedsort>
<namedsort id="B" name="B"><finiteintrange start="10" end="12"/></namedsort>
<namedsort id="C" name="C"><finiteintrange start="0" end="2"/></namedsort>
<namedsort id="E" name="E"><cyclicenumeration><feconstant id="a0" name="a0"/><feconstant id="a1" name="a1"/></cyclicenumeration></namedsort>
<namedsort id="F" name="F"><cyclicenumeration><feconstant id="b0" name="b0"/><feconstant id="b1" name="b1"/></cyclicenumeration></namedsort>
<variabledecl id="x" name="x"><usersort declaration="A"/></variabledecl>
<variabledecl id="y" name="y"><usersort declaration="B"/></variabledecl>
<variabledecl id="z" name="z"><usersort declaration="C"/></variabledecl>
<variabledecl id="e" name="e"><usersort declaration="E"/></variabledecl>
<variabledecl id="f" name="f"><usersort declaration="F"/></variabledecl>
</declarations></structure></declaration><page id="page"><transition id="t"><condition><structure>)"
          << guard
          << R"(</structure></condition></transition></page></net></pnml>)";
    auto builder = std::make_unique<ColoredPetriNetBuilder>(strings);
    builder->parse_model(model);
    return builder;
}

std::string variable(const char* name) {
    return "<subterm><variable refvariable=\"" + std::string(name) + "\"/></subterm>";
}

std::string integerConstant(int value, int start, int end) {
    return "<subterm><finiteintrangeconstant value=\"" + std::to_string(value) +
           "\"><finiteintrange start=\"" + std::to_string(start) + "\" end=\"" +
           std::to_string(end) + "\"/></finiteintrangeconstant></subterm>";
}

std::string enumConstant(const char* name) {
    return "<subterm><useroperator declaration=\"" + std::string(name) + "\"/></subterm>";
}

std::string comparison(const char* op, const std::string& left, const std::string& right) {
    return "<" + std::string(op) + ">" + left + right + "</" + op + ">";
}
}

BOOST_AUTO_TEST_CASE(DirectoryTest) {
    BOOST_REQUIRE(getenv("TEST_FILES"));
}

BOOST_AUTO_TEST_CASE(GuardComparisonsRejectDifferentColorTypes) {
    for (const auto* op : {"lt", "leq", "eq", "neq", "geq", "gt"}) {
        shared_string_set strings;
        BOOST_CHECK_THROW(parseGuard(comparison(op, variable("x"), variable("y")), strings), base_error);
        BOOST_CHECK_THROW(parseGuard(comparison(op, variable("x"), variable("z")), strings), base_error);
        BOOST_CHECK_THROW(parseGuard(comparison(op, variable("x"), variable("e")), strings), base_error);
        BOOST_CHECK_NO_THROW(parseGuard(comparison(op, variable("x"), variable("x")), strings));
    }
}

BOOST_AUTO_TEST_CASE(GuardUnaryOperandsRejectDifferentColorTypes) {
    const auto unary = [](const char* op, const char* name) {
        return "<subterm><" + std::string(op) + ">" + variable(name) + "</" + op + "></subterm>";
    };
    for (const auto* op : {"successor", "predecessor"}) {
        shared_string_set strings;
        BOOST_CHECK_THROW(parseGuard(comparison("eq", unary(op, "x"), unary(op, "y")), strings), base_error);
    }
}

BOOST_AUTO_TEST_CASE(GuardIntegerConstantsInheritVariableType) {
    for (const auto& guard : {
             comparison("eq", variable("x"), integerConstant(1, 0, 2)),
             comparison("eq", integerConstant(11, 10, 12), variable("y"))}) {
        shared_string_set strings;
        auto builder = parseGuard(guard, strings);
        const auto* compare = dynamic_cast<const CompareExpression*>(builder->transitions().front().guard.get());
        BOOST_REQUIRE(compare != nullptr);
        BOOST_CHECK_EQUAL((*compare)[0]->getColorType(builder->colors())->getName(),
                          (*compare)[1]->getColorType(builder->colors())->getName());
    }
}

BOOST_AUTO_TEST_CASE(GuardEnumerationOperandsRequireMatchingTypes) {
    for (const auto& guard : {
             comparison("eq", variable("e"), variable("f")),
             comparison("eq", variable("e"), enumConstant("b0"))}) {
        shared_string_set strings;
        BOOST_CHECK_THROW(parseGuard(guard, strings), base_error);
    }

    shared_string_set strings;
    auto builder = parseGuard(comparison("eq", variable("e"), enumConstant("a0")), strings);
    const auto* compare = dynamic_cast<const CompareExpression*>(builder->transitions().front().guard.get());
    BOOST_REQUIRE(compare != nullptr);
    BOOST_CHECK_EQUAL((*compare)[0]->getColorType(builder->colors())->getName(), "E");
    BOOST_CHECK_EQUAL((*compare)[1]->getColorType(builder->colors())->getName(), "E");
}

BOOST_AUTO_TEST_CASE(GuardLogicalBranchesMayUseDifferentTypes) {
    for (const auto* op : {"and", "or"}) {
        shared_string_set strings;
        BOOST_CHECK_NO_THROW(parseGuard("<" + std::string(op) + "><subterm>" +
            comparison("eq", variable("x"), integerConstant(1, 0, 2)) +
            "</subterm><subterm>" + comparison("eq", variable("y"), integerConstant(11, 10, 12)) +
            "</subterm></" + op + ">", strings));
    }
}

BOOST_AUTO_TEST_CASE(GuardRejectsEveryConstantOnlyComparison) {
    const auto constantEnum = comparison("eq", enumConstant("a0"), enumConstant("b0"));
    for (const auto& guard : {
             comparison("eq", integerConstant(1, 0, 2), integerConstant(2, 0, 2)),
             constantEnum,
             "<and><subterm>" + comparison("eq", variable("x"), variable("x")) +
                 "</subterm><subterm>" + constantEnum + "</subterm></and>"}) {
        shared_string_set strings;
        BOOST_CHECK_THROW(parseGuard(guard, strings), base_error);
    }
}

BOOST_AUTO_TEST_CASE(GuardRejectsUnknownVariables) {
    shared_string_set strings;
    BOOST_CHECK_THROW(parseGuard(comparison("eq", variable("missing"), variable("x")), strings), base_error);
}

BOOST_AUTO_TEST_CASE(ProductTypedVariablesAreRejected) {
    auto parse = [](const std::string& variableType) {
        std::stringstream model;
        model << R"(<pnml><net id="net" type="http://www.pnml.org/version-2009/grammar/symmetricnet">
<declaration><structure><declarations>
<namedsort id="A" name="A"><finiteintrange start="0" end="2"/></namedsort>
<namedsort id="P" name="P"><productsort><usersort declaration="A"/><usersort declaration="A"/></productsort></namedsort>
<variabledecl id="x" name="x"><usersort declaration=")" << variableType << R"("/></variabledecl>
</declarations></structure></declaration><page id="page"/></net></pnml>)";
        shared_string_set strings;
        ColoredPetriNetBuilder builder(strings);
        builder.parse_model(model);
    };
    BOOST_REQUIRE_NO_THROW(parse("A"));
    BOOST_REQUIRE_THROW(parse("P"), base_error);
}

BOOST_AUTO_TEST_CASE(InitialMarkingMismatch, * utf::timeout(10)) {

    std::string model("/models/color_mismatch.pnml");
    std::string query("/models/color_mismatch.xml");
    std::set<size_t> qnums{1};
    bool saw_exception = false;
    try {
        auto [pn, conditions, qstrings] = load_pn(model.c_str(),
            query.c_str(), qnums);
    } catch(base_error& ex)
    {
        saw_exception = true;
    }
    BOOST_REQUIRE(saw_exception);
}

BOOST_AUTO_TEST_CASE(InitialMarkingMatch, * utf::timeout(10)) {

    std::string model("/models/color_match.pnml");
    std::string query("/models/color_match.xml");
    std::set<size_t> qnums{1};
    bool saw_exception = false;
    try {
        auto [pn, conditions, qstrings] = load_pn(model.c_str(),
            query.c_str(), qnums);
        BOOST_REQUIRE_GE(pn->numberOfPlaces(), 5);

        BOOST_REQUIRE_GE(pn->numberOfTransitions(), 5);
    } catch(base_error& ex)
    {
        saw_exception = true;
    }

    BOOST_REQUIRE(!saw_exception);
}

BOOST_AUTO_TEST_CASE(InitialMarkingAllSubtractionHandled, * utf::timeout(10)) {

    std::string model("/models/initial-all-expression.pnml");

    std::set<size_t> qnums{1};
    bool saw_exception = false;
    try {
        shared_string_set sset;
        ColoredPetriNetBuilder originalCpnBuilder(sset);
        auto modelStream = loadFile(model.c_str());
        originalCpnBuilder.parse_model(modelStream);
        originalCpnBuilder.sort();

        std::stringstream writtenNet;
        PnmlWriter writer(originalCpnBuilder, writtenNet);
        writer.toColPNML();

        IntialMarkingCollector initialMarkingCollector;
        initialMarkingCollector.parse_model(writtenNet);
        auto p0 = initialMarkingCollector.getInitialMarking("P0");
        auto p2 = initialMarkingCollector.getInitialMarking("P2");
        auto p3 = initialMarkingCollector.getInitialMarking("P3");

        //test P0
        BOOST_REQUIRE_EQUAL(p0.size(), 2);
        for (const auto& [color, count] : p0) {
            if (color->getColorName() == "a") {
                BOOST_REQUIRE_EQUAL(count, 0);
            } else if (color->getColorName() == "b") {
                BOOST_REQUIRE_EQUAL(count, 1);
            } else if (color->getColorName() == "c") {
                BOOST_REQUIRE_EQUAL(count, 1);
            } else {
                BOOST_REQUIRE(false);
            }
        }

        //test P2
        BOOST_REQUIRE_EQUAL(p2.size(), 0);

        //test P3
        BOOST_REQUIRE_EQUAL(p3.size(), 3);
        for (const auto& [color, count] : p3) {
            if (color->getColorName() == "a") {
                BOOST_REQUIRE_EQUAL(count, 1);
            } else if (color->getColorName() == "b") {
                BOOST_REQUIRE_EQUAL(count, 1);
            } else if (color->getColorName() == "c") {
                BOOST_REQUIRE_EQUAL(count, 1);
            } else {
                BOOST_REQUIRE(false);
            }
        }
    } catch(base_error& ex)
    {
        saw_exception = true;
    }

    BOOST_REQUIRE(!saw_exception);
}

BOOST_AUTO_TEST_CASE(PhilosophersDynCOL03, * utf::timeout(100)) {

    std::string model("/models/PhilosophersDyn-COL-03/model.pnml");
    std::string query("/models/PhilosophersDyn-COL-03/ReachabilityCardinality.xml");
    std::vector<Reachability::ResultPrinter::Result> expected{
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied};
    ResultHandler handler;
    std::set<size_t> qnums{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    for(auto reduce : {false, true})
    {
        for(auto partition : {false, true})
        {
            for(auto symmetry : {false, true})
            {
                for(auto cfp : {false, true})
                {
                    for(auto approx : {false, true})
                    {
                        if (approx && !reduce)
                            continue;
                        if(approx && reduce) continue;
                        std::cerr << "\t" << model << ", " << query << std::boolalpha << " reduce=" << reduce << " partition=" << partition << " sym=" << symmetry << " cfp=" << cfp << " approx=" << approx << std::endl;
                        try {
                            auto [pn, conditions, qstrings] = load_pn(model.c_str(),
                                query.c_str(), qnums, TemporalLogic::CTL, reduce, partition, symmetry, cfp, approx);
                            for(auto i : qnums)
                            {
                                std::cerr << "\t\tQ[" << i << "] " << std::endl;
                                auto c2 = prepareForReachability(conditions[i]);
                                ReachabilitySearch strategy(*pn, handler, 0);
                                std::vector<Condition_ptr> vec{c2};
                                std::vector<Reachability::ResultPrinter::Result> results{Reachability::ResultPrinter::Unknown};
                                strategy.reachable(vec, results, Strategy::DFS, false, false, StatisticsLevel::None, false, 0);
                                if(!approx) // if it is approx, the answer could be anything, the handling-logic is in the result-printer
                                    BOOST_REQUIRE_EQUAL(expected[i], results[0]);
                            }
                        } catch (const base_error& er) {
                            BOOST_REQUIRE(approx);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(PetersonCOL2, * utf::timeout(100)) {

    std::string model("/models/Peterson-COL-2/model.pnml");
    std::string query("/models/Peterson-COL-2/ReachabilityCardinality.xml");
    std::vector<Reachability::ResultPrinter::Result> expected{
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::NotSatisfied,
        Reachability::ResultPrinter::Satisfied};
    ResultHandler handler;
    std::set<size_t> qnums{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    for(auto reduce : {false, true})
    {
        for(auto partition : {false, true})
        {
            for(auto symmetry : {false, true})
            {
                for(auto cfp : {false, true})
                {
                    for(auto approx : {false, true})
                    {
                        std::cerr << "\t" << model << ", " << query << std::boolalpha << " reduce=" << reduce << " partition=" << partition << " sym=" << symmetry << " cfp=" << cfp << " approx=" << approx << std::endl;
                        try {
                            auto [pn, conditions, qstrings] = load_pn(model.c_str(),
                                query.c_str(), qnums, TemporalLogic::CTL, reduce, partition, symmetry, cfp, approx);
                            for(auto i : qnums)
                            {
                                std::cerr << "\t\tQ[" << i << "] " << std::endl;
                                auto c2 = prepareForReachability(conditions[i]);
                                ReachabilitySearch strategy(*pn, handler, 0);
                                std::vector<Condition_ptr> vec{c2};
                                std::vector<Reachability::ResultPrinter::Result> results{Reachability::ResultPrinter::Unknown};
                                strategy.reachable(vec, results, Strategy::DFS, false, false, StatisticsLevel::None, false, 0);
                                if(!approx)
                                    BOOST_REQUIRE_EQUAL(expected[i], results[0]);
                                else
                                {
                                    // the solver does not know that it is solving approx.
                                    // result-printer actually deals with it, so cannot test for now
                                    //BOOST_REQUIRE(expected[i] == results[0] || // either solved correctly or not determined.
                                    //    (results[0] != Reachability::ResultPrinter::Satisfied && results[0] != Reachability::ResultPrinter::NotSatisfied));
                                }
                            }
                        } catch (const base_error& er) {
                            std::cerr << er.what() << std::endl;
                            BOOST_REQUIRE(false);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(UtilityControlRoomCOLZ2T3N04, * utf::timeout(100)) {

    std::string model("/models/UtilityControlRoom-COL-Z2T3N04/model.pnml");
    std::string query("/models/UtilityControlRoom-COL-Z2T3N04/ReachabilityCardinality.xml");
    // this model is to large too verify as a test, but unfolding should be ok.
    // the unfolding provoked an error in the CFP of colored nets.
    std::set<size_t> qnums{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    for(auto reduce : {false, true})
    {
        for(auto partition : {false, true})
        {
            for(auto symmetry : {false, true})
            {
                for(auto cfp : {false, true})
                {
                    for(auto approx : {false, true})
                    {
                        std::cerr << "\t" << model << ", " << query << std::boolalpha << " reduce=" << reduce << " partition=" << partition << " sym=" << symmetry << " cfp=" << cfp << " approx=" << approx << std::endl;
                        try {
                            auto [pn, conditions, qstrings] = load_pn(model.c_str(),
                                query.c_str(), qnums, TemporalLogic::CTL, reduce, partition, symmetry, cfp, approx);
                            BOOST_REQUIRE(pn->numberOfTransitions() > 0);
                            BOOST_REQUIRE(pn->numberOfPlaces() > 0);
                        } catch (const base_error& er) {
                            std::cerr << er.what() << std::endl;
                            BOOST_REQUIRE(false);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(NeoElectionCOL3, * utf::timeout(100)) {

    std::string model("/models/NeoElection-COL-3/model.pnml");
    std::string query("/models/NeoElection-COL-3/ReachabilityCardinality.xml");
    // this model is to large too verify as a test, but unfolding should be ok.
    // the unfolding provoked an error in the CFP of colored nets.
    std::set<size_t> qnums{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    for(auto reduce : {false, true})
    {
        for(auto partition : {false, true})
        {
            for(auto symmetry : {false, true})
            {
                for(auto cfp : {false, true})
                {
                    for(auto approx : {false, true})
                    {
                        std::cerr << "\t" << model << ", " << query << std::boolalpha << " reduce=" << reduce << " partition=" << partition << " sym=" << symmetry << " cfp=" << cfp << " approx=" << approx << std::endl;
                        try {
                            auto [pn, conditions, qstrings] = load_pn(model.c_str(),
                                query.c_str(), qnums, TemporalLogic::CTL, reduce, partition, symmetry, cfp, approx);
                            BOOST_REQUIRE(pn->numberOfTransitions() > 0);
                            BOOST_REQUIRE(pn->numberOfPlaces() > 0);
                        } catch (const base_error& er) {
                            std::cerr << er.what() << std::endl;
                            BOOST_REQUIRE(false);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(RangeNotOne, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/intrangeNotOne/model.pnml",
        "/models/intrangeNotOne/query.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(UnfoldLoop, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unfolding_loop.pnml",
        "/models/unfolding_loop.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

BOOST_AUTO_TEST_CASE(AllPlaceInterval, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/all_place_interval.pnml",
        "/models/all_place_interval.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(AllPlaceProduct, * utf::timeout(2)) {

    std::string model("/models/all_place_product.pnml");
    std::string query("/models/all_place_product.xml");
    std::set<size_t> qnums{0,1,2};
    ResultHandler handler;
    for(auto reduce : {false, true})
    {
        for(auto partition : {false, true})
        {
            for(auto symmetry : {false, true})
            {
                for(auto cfp : {false, true})
                {
                    for(auto approx : {false, true})
                    {
                        std::cerr << "\t" << model << ", " << query << std::boolalpha << " reduce=" << reduce << " partition=" << partition << " sym=" << symmetry << " cfp=" << cfp << " approx=" << approx << std::endl;
                        try {
                            auto [pn, conditions, qstrings] = load_pn(model.c_str(),
                                query.c_str(), qnums, TemporalLogic::CTL, reduce, partition, symmetry, cfp, approx);
                            BOOST_REQUIRE(pn->numberOfPlaces() > 0);
                            ReachabilitySearch strategy(*pn, handler, 0);
                            std::vector<Condition_ptr> vec{conditions[0], conditions[1], conditions[2]};
                            std::vector<Reachability::ResultPrinter::Result> results{Reachability::ResultPrinter::Unknown, Reachability::ResultPrinter::Unknown, Reachability::ResultPrinter::Unknown};
                            strategy.reachable(vec, results, Strategy::DFS, false, false, StatisticsLevel::None, false, 0);
                            if(!approx)
                            {
                                BOOST_REQUIRE_EQUAL(Reachability::ResultPrinter::Satisfied, results[0]);
                                BOOST_REQUIRE_EQUAL(Reachability::ResultPrinter::NotSatisfied, results[1]);
                                BOOST_REQUIRE_EQUAL(Reachability::ResultPrinter::Satisfied, results[2]);
                            }
                        } catch (const base_error& er) {
                            std::cerr << er.what() << std::endl;
                            BOOST_REQUIRE(false);
                        }
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(TokenRingAll, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/error-all-token-ring.pnml",
        "/models/error-all-token-ring.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(TokenRingAll2, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/error-all-token-ring-2.pnml",
        "/models/error-all-token-ring-2.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

BOOST_AUTO_TEST_CASE(SubtractionUnfolding, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/subtraction_unfolding.pnml",
        "/models/subtraction_unfolding.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(UnfoldingAndOverapproxCpnSubtractionError, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unfolding_and_overapprox_cpn_subtraction_error.pnml",
        "/models/unfolding_and_overapprox_cpn_subtraction_error.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(SubtractionBug, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/subtraction_bug.pnml",
        "/models/subtraction_bug.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(FixpointAndPartitioningError, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/fixpoint_and_partitioning_error.pnml",
        "/models/fixpoint_and_partitioning_error.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(SubtractionErrorUnfolding, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/subtraction_error_unfolding.pnml",
        "/models/subtraction_error_unfolding.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

BOOST_AUTO_TEST_CASE(SubtractionErrorUnfoldingNonEmptyMarking, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/subtraction_error_unfolding_nonempty_marking.pnml",
        "/models/subtraction_error_unfolding_nonempty_marking.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// Tokens of different equivalence classes must not end up in the same unfolded place,
// here (W, W) and (S, W), which T needs one of each
BOOST_AUTO_TEST_CASE(PartitioningCollidingPlaceIds, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_colliding_place_ids.pnml",
        "/models/partitioning_colliding_place_ids.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// Same bug, where T2 could take a token of another color that T produced
BOOST_AUTO_TEST_CASE(PartitioningCollidingPlaceIdsOutput, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_colliding_place_ids_output.pnml",
        "/models/partitioning_colliding_place_ids_output.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// The class must be part of the id, as overlapping classes can have the same first color
BOOST_AUTO_TEST_CASE(PartitioningOverlappingClasses, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_overlapping_classes.pnml",
        "/models/partitioning_overlapping_classes.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Launchpad bug #2193245: a variable occurring at several positions of one tuple
// on an arc (e.g. 1'(a, a)) must make those positions diagonal in the partition.
BOOST_AUTO_TEST_CASE(PartitioningRepeatedVariableInTuple, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_repeated_variable_in_tuple.pnml",
        "/models/partitioning_repeated_variable_in_tuple.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same bug, with the repeated variable at non-adjacent positions of a 3-tuple: 1'(a, b, a).
BOOST_AUTO_TEST_CASE(PartitioningRepeatedVariableInTriple, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_repeated_variable_in_triple.pnml",
        "/models/partitioning_repeated_variable_in_triple.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same bug, on a place fed by 1'(a, b) and read by 1'(x, x): the diagonal positions
// must also propagate back through the producing transition.
BOOST_AUTO_TEST_CASE(PartitioningRepeatedVariableDownstreamPlace, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_repeated_variable_downstream_place.pnml",
        "/models/partitioning_repeated_variable_downstream_place.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Launchpad bug #2193385: a variable in a term of an arc other than the last one
// (e.g. a in 1'(a, E) + 1'(b, S)) that is shared with another input arc must be
// diagonal in both places.
BOOST_AUTO_TEST_CASE(PartitioningSharedVariableInFirstTerm, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_shared_variable_in_first_term.pnml",
        "/models/partitioning_shared_variable_in_first_term.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same bug, with the multi-term arc being an output arc to a diagonal place.
BOOST_AUTO_TEST_CASE(PartitioningOutputVariableInFirstTerm, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_output_variable_in_first_term.pnml",
        "/models/partitioning_output_variable_in_first_term.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same bug, with the variable being compared to another one in the guard.
BOOST_AUTO_TEST_CASE(PartitioningGuardVariableInFirstTerm, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_guard_variable_in_first_term.pnml",
        "/models/partitioning_guard_variable_in_first_term.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// A variable shared with an input place that is diagonal from the start (here because
// of an inhibitor arc) must still be diagonal in the other input places.
BOOST_AUTO_TEST_CASE(PartitioningSharedVariableInhibitedPlace, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_shared_variable_inhibited_place.pnml",
        "/models/partitioning_shared_variable_inhibited_place.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// A variable after a constant term (e.g. b in 1'S + 1'b) must be matched against its own
// term, and not against the constant.
BOOST_AUTO_TEST_CASE(ConstantTermBeforeVariable, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/constant_term_before_variable.pnml",
        "/models/constant_term_before_variable.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// Same bug on an output arc (1'S + 1'a) when partitioning is enabled.
BOOST_AUTO_TEST_CASE(ConstantTermBeforeOutputVariable, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/constant_term_before_output_variable.pnml",
        "/models/constant_term_before_output_variable.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// Same bug on an output arc with a constant term on both sides of the variable. This read
// out of bounds, so the answer varied between runs.
BOOST_AUTO_TEST_CASE(ConstantTermBeforeVariableOutput, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/constant_term_before_variable_output.pnml",
        "/models/constant_term_before_variable_output.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// A variable that only occurs in the subtracted term of an arc is not restricted by the
// tokens in the place.
BOOST_AUTO_TEST_CASE(VariableInSubtractedTerm, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/variable_in_subtracted_term.pnml",
        "/models/variable_in_subtracted_term.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// The terms must be numbered in the same way in all visitors when a subtraction is nested in
// a sum, here b in (2'a - 1'a) + (2'E + 1'b).
BOOST_AUTO_TEST_CASE(NestedSubtractionBeforeVariable, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/nested_subtraction_before_variable.pnml",
        "/models/nested_subtraction_before_variable.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// A variable that only occurs on an output arc, here b in (S, b), must get the colors of its own
// tuple position.
BOOST_AUTO_TEST_CASE(UnboundOutputVariable, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variable.pnml",
        "/models/unbound_output_variable.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// Same bug with several variables in the same position. This read out of bounds.
BOOST_AUTO_TEST_CASE(UnboundOutputVariablesInSum, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variables_in_sum.pnml",
        "/models/unbound_output_variables_in_sum.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// The colors of an equivalence class are not interchangeable in a subtraction, here b in 1'b - 1'W.
BOOST_AUTO_TEST_CASE(UnboundOutputVariableInSubtraction, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variable_in_subtraction.pnml",
        "/models/unbound_output_variable_in_subtraction.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// A subtraction inside a sum, here 1'a + (1'W - 1'b), may need fewer colors than its terms contain.
BOOST_AUTO_TEST_CASE(NestedSubtractionInputArc, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/nested_subtraction_input_arc.pnml",
        "/models/nested_subtraction_input_arc.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// An unbound variable that also occurs on an inhibitor arc needs all colors.
BOOST_AUTO_TEST_CASE(UnboundOutputVariableInhibitor, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variable_inhibitor.pnml",
        "/models/unbound_output_variable_inhibitor.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// An unbound variable on two output arcs must suit the equivalence classes of both places.
BOOST_AUTO_TEST_CASE(UnboundOutputVariableOnTwoArcs, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variable_on_two_arcs.pnml",
        "/models/unbound_output_variable_on_two_arcs.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// The successor of a representative color need not be a representative color.
BOOST_AUTO_TEST_CASE(UnboundOutputVariableSuccessor, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variable_successor.pnml",
        "/models/unbound_output_variable_successor.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// All colors are needed at a diagonal position.
BOOST_AUTO_TEST_CASE(UnboundOutputVariableDiagonal, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/unbound_output_variable_diagonal.pnml",
        "/models/unbound_output_variable_diagonal.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// 2'a needs two tokens of the same color, just as 1'a + 1'a, so the colors of the place cannot be merged.
BOOST_AUTO_TEST_CASE(PartitioningWeightedInputVariable, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_weighted_input_variable.pnml",
        "/models/partitioning_weighted_input_variable.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same bug, with a tuple.
BOOST_AUTO_TEST_CASE(PartitioningWeightedInputTuple, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_weighted_input_tuple.pnml",
        "/models/partitioning_weighted_input_tuple.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same bug, with 1'W + 2'c on the arc and tokens from another transition: E, S and W must not fire it.
BOOST_AUTO_TEST_CASE(PartitioningWeightedInputVariableInSum, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_weighted_input_variable_in_sum.pnml",
        "/models/partitioning_weighted_input_variable_in_sum.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// T has a variable on its input arc only. Colors that reach P after T was first considered must still be bound to it.
BOOST_AUTO_TEST_CASE(ColorFixpointInputVariable, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/color_fixpoint_input_variable.pnml",
        "/models/color_fixpoint_input_variable.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// A tuple position can become diagonal after the place has been split into classes that
// differ in that position. The classes must then be rebuilt so that they do not overlap.
BOOST_AUTO_TEST_CASE(PartitioningLateDiagonalOutput, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_late_diagonal_output.pnml",
        "/models/partitioning_late_diagonal_output.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}

// Same, where the position becomes diagonal because of an output arc: the place must be
// handled again for its other transitions.
BOOST_AUTO_TEST_CASE(PartitioningLateDiagonalRequeued, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_late_diagonal_requeued.pnml",
        "/models/partitioning_late_diagonal_requeued.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// A guard that restricts a diagonal position may not hide that a class has to be split.
BOOST_AUTO_TEST_CASE(PartitioningDiagonalGuard, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_diagonal_guard.pnml",
        "/models/partitioning_diagonal_guard.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// Subtracting several intervals that together cover an interval must leave nothing of it.
BOOST_AUTO_TEST_CASE(PartitioningSplitCoveredInterval, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_split_covered_interval.pnml",
        "/models/partitioning_split_covered_interval.xml",
        singleQueryExpect(Reachability::ResultPrinter::Satisfied)
    );
}

// 2'(a,E) makes the first position of P2 diagonal. E and W in P1 must stay apart, as T0 only takes E.
BOOST_AUTO_TEST_CASE(PartitioningWeightedTupleLateDiagonal, * utf::timeout(2)) {
    runReachabilityMatrixTest(
        "/models/partitioning_weighted_tuple_late_diagonal.pnml",
        "/models/partitioning_weighted_tuple_late_diagonal.xml",
        singleQueryExpect(Reachability::ResultPrinter::NotSatisfied)
    );
}
