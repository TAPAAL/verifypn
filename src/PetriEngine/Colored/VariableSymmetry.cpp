
#include "PetriEngine/Colored/VariableSymmetry.h"
#include "PetriEngine/Colored/ColoredPetriNetBuilder.h"
#include "PetriEngine/Colored/SymmetryVisitor.h"
#include "PetriEngine/Colored/VariableVisitor.h"

#include <cstdint>
#include <iterator>
#include <map>
#include <string>

namespace PetriEngine {
    namespace Colored {

        namespace {
            // Collects the terms of an arc expression, with their weights, after swapping two variables.
            class SwappedTermsVisitor : public ColorExpressionVisitor {
                const Variable* _first;
                const Variable* _second;
                std::map<std::string, uint64_t> _terms;
                std::string _term;
                uint64_t _weight = 1;
                bool _supported = true;

                void addPointer(char kind, const void* pointer) {
                    _term += kind + std::to_string(reinterpret_cast<uintptr_t>(pointer)) + ' ';
                }

            public:
                SwappedTermsVisitor(const Variable* first, const Variable* second)
                    : _first(first), _second(second) {}

                void accept(const DotConstantExpression*) override { _term += "dot "; }

                void accept(const VariableExpression* e) override {
                    const auto* variable = e->variable();
                    if (variable == _first) variable = _second;
                    else if (variable == _second) variable = _first;
                    addPointer('v', variable);
                }

                void accept(const UserOperatorExpression* e) override { addPointer('c', e->user_operator()); }

                void accept(const SuccessorExpression* e) override {
                    _term += "++ ";
                    e->child()->visit(*this);
                }

                void accept(const PredecessorExpression* e) override {
                    _term += "-- ";
                    e->child()->visit(*this);
                }

                void accept(const TupleExpression* e) override {
                    _term += "( ";
                    for (const auto& color : *e) color->visit(*this);
                    _term += ") ";
                }

                void accept(const AllExpression*) override { _supported = false; }

                void accept(const NumberOfExpression* e) override {
                    for (const auto& color : *e) {
                        _term.clear();
                        color->visit(*this);
                        _terms[_term] += _weight * e->number();
                    }
                }

                void accept(const AddExpression* e) override {
                    for (const auto& constituent : *e) constituent->visit(*this);
                }

                void accept(const ScalarProductExpression* e) override {
                    const auto weight = _weight;
                    _weight *= e->scalar();
                    e->child()->visit(*this);
                    _weight = weight;
                }

                void accept(const SubtractExpression*) override { _supported = false; }

                // Guards do not occur in arc expressions
                void accept(const LessThanExpression*) override { _supported = false; }
                void accept(const LessThanEqExpression*) override { _supported = false; }
                void accept(const EqualityExpression*) override { _supported = false; }
                void accept(const InequalityExpression*) override { _supported = false; }
                void accept(const AndExpression*) override { _supported = false; }
                void accept(const OrExpression*) override { _supported = false; }

                bool supported() const { return _supported; }
                const std::map<std::string, uint64_t>& terms() const { return _terms; }
            };

            // Whether any reordering of the variables gives the same arc expression.
            // Swaps of neighbours are enough, as they generate all reorderings.
            bool isSymmetricIn(const ArcExpression& expr, const std::set<const Variable*>& variables) {
                SwappedTermsVisitor original(nullptr, nullptr);
                expr.visit(original);
                if (!original.supported()) return false;
                for (auto it = variables.begin(); std::next(it) != variables.end(); ++it) {
                    SwappedTermsVisitor swapped(*it, *std::next(it));
                    expr.visit(swapped);
                    if (swapped.terms() != original.terms()) return false;
                }
                return true;
            }
        }

        void VariableSymmetry::default_init() {
            _symmetric_var_map.clear();
            auto& transitions = _builder.transitions();
            _symmetric_var_map.resize(transitions.size());
        }

        void VariableSymmetry::compute() {
            default_init();
            if (_builder.isColored()) {
                auto& transitions = _builder.transitions();
                for (uint32_t transitionId = 0; transitionId < transitions.size(); transitionId++) {
                    const Colored::Transition &transition = transitions[transitionId];
                    if (transition.skipped) continue;
                    if (transition.guard) {
                        continue;
                        //the variables cannot appear on the guard
                    }

                    for (const auto &inArc : transition.input_arcs) {
                        std::set<const Colored::Variable*> inArcVars;

                        //Application of symmetric variables for partitioned places is currently unhandled
                        if (_partition.computed() && !_partition.partition()[inArc.place].isDiagonal()) {
                            continue;
                        }

                        //the expressions is eligible if it is an addexpression that contains only
                        //numberOfExpressions with the same number
                        auto [isEligible, numbers] = Colored::SymmetryVisitor::eligible_for_symmetry(*inArc.expr);

                        if (isEligible && numbers.size() > 1) {
                            Colored::VariableVisitor::get_variables(*inArc.expr, inArcVars);
                            //It cannot be symmetric with anything if there is only one variable
                            if (inArcVars.size() < 2) {
                                continue;
                            }
                            if (!isSymmetricIn(*inArc.expr, inArcVars)) {
                                continue;
                            }
                            if (occursOnInhibitorArc(transitionId, inArcVars)) {
                                continue;
                            }
                            //The variables may appear only on one input arc and one output arc
                            checkSymmetricVarsInArcs(transition, inArc, inArcVars, isEligible);


                            //All the variables have to appear on exactly one output arc and nowhere else
                            checkSymmetricVarsOutArcs(transition, inArcVars, isEligible);
                        } else {
                            isEligible = false;
                        }
                        if (isEligible) {
                            _symmetric_var_map[transitionId].emplace_back(inArcVars);
                        }
                    }
                }
            }
        }

        bool VariableSymmetry::occursOnInhibitorArc(uint32_t transitionId, const std::set<const Colored::Variable*> &variables) const {
            for (const auto& arc : _builder.inhibitors()) {
                if (arc.transition != transitionId || arc.expr == nullptr) {
                    continue;
                }
                std::set<const Colored::Variable*> arcVars;
                Colored::VariableVisitor::get_variables(*arc.expr, arcVars);
                for (auto* var : variables) {
                    if (arcVars.find(var) != arcVars.end()) {
                        return true;
                    }
                }
            }
            return false;
        }

        void VariableSymmetry::checkSymmetricVarsInArcs(const Colored::Transition &transition, const Colored::Arc &inArc, const std::set<const Colored::Variable*> &inArcVars, bool &isEligible) const {
            for (auto& otherInArc : transition.input_arcs) {
                if (inArc.place == otherInArc.place) {
                    continue;
                }
                std::set<const Colored::Variable*> otherArcVars;
                Colored::VariableVisitor::get_variables(*otherInArc.expr, otherArcVars);
                for (auto* var : inArcVars) {
                    if (otherArcVars.find(var) != otherArcVars.end()) {
                        isEligible = false;
                        break;
                    }
                }
            }
        }

        void VariableSymmetry::checkSymmetricVarsOutArcs(const Colored::Transition &transition, const std::set<const Colored::Variable*> &inArcVars, bool &isEligible) const {
            uint32_t numArcs = 0;
            bool foundSomeVars = false;
            for (auto& outputArc : transition.output_arcs) {
                bool foundArc = true;
                std::set<const Colored::Variable*> otherArcVars;
                Colored::VariableVisitor::get_variables(*outputArc.expr, otherArcVars);
                for (auto* var : inArcVars) {
                    if (otherArcVars.find(var) == otherArcVars.end()) {
                        foundArc = false;
                    } else {
                        foundSomeVars = true;
                    }
                }
                if (foundArc) {
                    //Application of symmetric variables for partitioned places is currently unhandled
                    if (_partition.computed() && !_partition.partition()[outputArc.place].isDiagonal()) {
                        isEligible = false;
                        break;
                    }
                    if (!isSymmetricIn(*outputArc.expr, inArcVars)) {
                        isEligible = false;
                        break;
                    }
                    numArcs++;
                    //All vars were present
                    foundSomeVars = false;
                }
                //If some vars are present the vars are not eligible
                if (foundSomeVars) {
                    isEligible = false;
                    break;
                }
            }

            if (numArcs != 1) {
                isEligible = false;
            }
        }

        void VariableSymmetry::printSymmetricVariables() const {
            for (uint32_t transitionId = 0; transitionId < _builder.transitions().size(); transitionId++) {
                const auto &transition = _builder.transitions()[transitionId];
                if (_symmetric_var_map[transitionId].empty()) {
                    std::cout << "Transition " << transition.name << " has no symmetric variables" << std::endl;
                } else {
                    std::cout << "Transition " << transition.name << " has symmetric variables: " << std::endl;
                    for (const auto &set : _symmetric_var_map[transitionId]) {
                        std::string toPrint = "SET: ";
                        for (auto* variable : set) {
                            toPrint += variable->name + ", ";
                        }
                        std::cout << toPrint << std::endl;
                    }
                }
            }
        }
    }
}
