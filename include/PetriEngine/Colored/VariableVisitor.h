/* Copyright (C) 2020  Alexander Bilgram <alexander@bilgram.dk>,
 *                     Peter Haar Taankvist <ptaankvist@gmail.com>,
 *                     Thomas Pedersen <thomas.pedersen@stofanet.dk>
 *                     Andreas H. Klostergaard
 *                     Peter G. Jensen <root@petergjoel.dk>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */


/*
 * File:   VariablesVisitor.h
 * Author: Peter G. Jensen
 *
 * Created on 11 February 2022, 11.03
 */

#ifndef VARIABLESVISITOR_H
#define VARIABLESVISITOR_H

#include <algorithm>

#include "Expressions.h"
#include "Colors.h"

namespace PetriEngine {
    namespace Colored {

        class VariableVisitor : public ColorExpressionVisitor {
            uint32_t _index = 0;
            uint32_t _tupleIndex = 0;
            uint32_t _term = 0; // the arc term being visited
            uint32_t _terms = 0; // number of arc terms seen so far
            uint32_t _multiplicity = 0; // multiplicity of the arc term being visited
            uint32_t _scalar = 1; // product of the scalars around the expression being visited
            std::set<const Colored::Variable*> _repeated; // variables in terms with a multiplicity above 1
            std::vector<const ArcExpression*> _subtracted; // visited last, so that added terms are numbered as in ArcIntervalVisitor
            std::set<const Colored::Variable*>& _variables;
            std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>>& _tuples;
            PositionVariableMap& _varPositions;
            VariableModifierMap& _varModifiers;
            const bool _include_subtracts;

        public:
            VariableVisitor(std::set<const Colored::Variable*>& variables, PositionVariableMap& varPositions,
                    VariableModifierMap& varModifierMap, std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>>& _tuples, bool includeSubtracts)
            : _variables(variables), _tuples(_tuples), _varPositions(varPositions), _varModifiers(varModifierMap), _include_subtracts(includeSubtracts) {

            }


            virtual void accept(const DotConstantExpression* e)
            {
            }

            virtual void accept(const VariableExpression* e)
            {
                _variables.insert(e->variable());
                if(_multiplicity > 1) _repeated.insert(e->variable());
                _varPositions[_index] = e->variable();
                if(_tupleIndex > 0){
                    _tuples[_tupleIndex].emplace_back(e);
                }
                auto& modifiers = _varModifiers[e->variable()];
                if(modifiers.size() <= _term) modifiers.resize(_term + 1);
                modifiers[_term][_index] = 0;
            }

            virtual void accept(const UserOperatorExpression* e)
            {
                if(_tupleIndex > 0){
                    _tuples[_tupleIndex].emplace_back(e);
                }
            }

            virtual void accept(const SuccessorExpression* e)
            {
                // Relies on tuples not being nested
                if(_tupleIndex > 0){
                    _tuples[_tupleIndex].emplace_back(e);
                }
                //save index before evaluating nested expression to decrease all the correct modifiers
                auto indexBefore = _index;
                e->child()->visit(*this);
                for(auto& varModifierPair : _varModifiers){
                    if(varModifierPair.second.size() <= _term) continue;
                    for(auto& idModPair : varModifierPair.second[_term]){
                        if(idModPair.first <= _index && idModPair.first >= indexBefore){
                            --idModPair.second;
                        }
                    }
                }
            }

            virtual void accept(const PredecessorExpression* e)
            {
                // Relies on tuples not being nested
                if(_tupleIndex > 0){
                    _tuples[_tupleIndex].emplace_back(e);
                }
                //save index before evaluating nested expression to decrease all the correct modifiers
                auto indexBefore = _index;
                e->child()->visit(*this);
                for(auto& varModifierPair : _varModifiers){
                    if(varModifierPair.second.size() <= _term) continue;
                    for(auto& idModPair : varModifierPair.second[_term]){
                        if(idModPair.first <= _index && idModPair.first >= indexBefore){
                            ++idModPair.second;
                        }
                    }
                }
            }

            virtual void accept(const TupleExpression* tup)
            {
                _tupleIndex = _tuples.size() + 1;
                for (const auto& elem : *tup) {
                    elem->visit(*this);
                    ++_index;
                }
                _tupleIndex = 0;
            }

            virtual void accept(const LessThanExpression* e)
            {
                for(auto i : {0,1})
                {
                    _index = 0;
                    (*e)[i]->visit(*this);
                }
            }

            virtual void accept(const LessThanEqExpression* e)
            {
                for(auto i : {0,1})
                {
                    _index = 0;
                    (*e)[i]->visit(*this);
                }
            }

            virtual void accept(const EqualityExpression* e)
            {
                for(auto i : {0,1})
                {
                    _index = 0;
                    (*e)[i]->visit(*this);
                }
            }

            virtual void accept(const InequalityExpression* e)
            {
                for(auto i : {0,1})
                {
                    _index = 0;
                    (*e)[i]->visit(*this);
                }
            }

            virtual void accept(const AndExpression* e)
            {
                for(auto i : {0,1})
                {
                    _index = 0;
                    (*e)[i]->visit(*this);
                }
            }

            virtual void accept(const OrExpression* e)
            {
                for(auto i : {0,1})
                {
                    _index = 0;
                    (*e)[i]->visit(*this);
                }
            }

            virtual void accept(const AllExpression* all)
            {
            }

            virtual void accept(const NumberOfExpression* no)
            {
                _term = _terms++;
                _multiplicity = _scalar * no->number();
                //TODO: can there be more than one element in a number of expression?
                for(auto& e : *no)
                {
                    _index = 0;
                    e->visit(*this);
                }
            }

            virtual void accept(const AddExpression* add)
            {
                for (const auto& elem : *add) {
                    elem->visit(*this);
                }
            }

            virtual void accept(const SubtractExpression* sub)
            {
                (*sub)[0]->visit(*this);
                //We ignore the restrictions imposed by the subtraction for now
                if(_include_subtracts){
                    _subtracted.push_back((*sub)[1].get());
                }
            }

            virtual void accept(const ScalarProductExpression* scalar)
            {
                _index = 0;
                const auto outerScalar = _scalar;
                _scalar *= scalar->scalar();
                scalar->child()->visit(*this);
                _scalar = outerScalar;
            }

            // The variables that occur in a term with a multiplicity above 1, such as a in 2'a
            static inline std::set<const Colored::Variable*> get_repeated_variables(const ArcExpression& e) {
                std::set<const Colored::Variable*> variables;
                std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>> tuples;
                PositionVariableMap varPositions;
                VariableModifierMap varModifierMap;
                VariableVisitor v(variables, varPositions, varModifierMap, tuples, true);
                e.visit(v);
                for(size_t i = 0; i < v._subtracted.size(); ++i) v._subtracted[i]->visit(v);
                return std::move(v._repeated);
            }

            static inline void get_variables(Expression& e, std::set<const Colored::Variable*>& variables, PositionVariableMap& varPositions, VariableModifierMap& varModifierMap, std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>>& tuples, bool includeSubtracts) {
                VariableVisitor v(variables, varPositions, varModifierMap, tuples, includeSubtracts);
                e.visit(v);
                for(size_t i = 0; i < v._subtracted.size(); ++i) v._subtracted[i]->visit(v);
                // every variable has one entry per term, empty where it does not occur
                for(auto& pair : varModifierMap) {
                    pair.second.resize(std::max(v._terms, 1u));
                }
            }

            static inline void get_variables(Expression& e, std::set<const Colored::Variable*>& variables, PositionVariableMap& varPositions, VariableModifierMap& varModifierMap, bool includeSubtracts) {
                std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>> tuples;
                get_variables(e, variables, varPositions, varModifierMap, tuples, includeSubtracts);
            }

            static inline void get_variables(Expression& e, std::set<const Colored::Variable*>& variables, PositionVariableMap& varPositions) {
                VariableModifierMap varModifierMap;
                std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>> tuples;
                get_variables(e, variables, varPositions, varModifierMap, tuples, true);
            }

            static inline void get_variables(Expression& e, std::set<const Colored::Variable*>& variables) {
                PositionVariableMap varPositions;
                VariableModifierMap varModifierMap;
                std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>> tuples;

                get_variables(e, variables, varPositions, varModifierMap, tuples, true);
            }

            static inline void get_variables(Expression& e, std::set<const Colored::Variable*>& variables, std::unordered_map<uint32_t, std::vector<const Colored::ColorExpression*>>& tuples) {
                PositionVariableMap varPositions;
                VariableModifierMap varModifierMap;

                get_variables(e, variables, varPositions, varModifierMap, tuples, true);
            }
        };
    }
}

#endif /* VARIABLESVISITOR_H */

