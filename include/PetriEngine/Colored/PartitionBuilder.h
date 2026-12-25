#include <chrono>
#include <unordered_map>
#include <set>
#include "ColoredNetStructures.h"
#include "EquivalenceVec.h"
#include "IntervalGenerator.h"

#ifndef PARTITIONBUILDER_H
#define PARTITIONBUILDER_H


namespace PetriEngine {
    namespace Colored {
        class PartitionBuilder {


            public:
                PartitionBuilder(const std::vector<Transition> &transitions,
                                const std::vector<Place> &places);

                PartitionBuilder(const std::vector<Transition> &transitions,
                                const std::vector<Place> &places,
                                const std::vector<Colored::ColorFixpoint> *placeColorFixpoints);

                ~PartitionBuilder() {}

                //void initPartition();
                bool compute(int32_t timeout, const std::unordered_map<uint32_t, std::set<uint32_t>>& queryColors = {});
                void printPartion() const;
                void assignColorMap(std::vector<EquivalenceVec> &partition) const;

                const std::vector<EquivalenceVec>& partition() const{
                    return _partition;
                }

                bool computed() const {
                    return _computed;
                }

                double time() const {
                    return _time;
                }

            private:
                const std::vector<Transition> &_transitions;
                const std::vector<Place> &_places;
                std::vector<bool> _inQueue;
                std::vector<EquivalenceVec> _partition;
                const PetriEngine::Colored::IntervalGenerator _interval_generator = IntervalGenerator();
                std::vector<uint32_t> _placeQueue;
                bool _computed = false;
                double _time = 0;
                std::chrono::high_resolution_clock::time_point _deadline;
                bool _interrupted = false; // the time limit was reached while handling a transition
                const std::vector<Colored::ColorFixpoint> *_fixed_point = nullptr;

                void init(const std::unordered_map<uint32_t, std::set<uint32_t>>& queryColors);

                //Returns true only if a class of the place was really split
                bool splitPartition(EquivalenceVec equivalenceVec, uint32_t placeId);

                void handleTransition(uint32_t transitionId, uint32_t postPlaceId);
                void handleTransition(const Transition &transitionId, const uint32_t postPlaceId, const Arc *postArc);

                void handleLeafTransitions();

                void addToQueue(uint32_t placeId);
                void markPosition(uint32_t placeId, uint32_t position);

                bool checkTupleDiagonal(uint32_t placeId);
                bool checkDiagonal(uint32_t placeId);

                void handleInArcs(const Transition &transition, std::set<const Colored::Variable*> &diagonalVars, const VariableModifierMap &postVarModifierMap, const std::vector<PetriEngine::Colored::VariableIntervalMap> &varMaps, uint32_t postPlaceId);

                void applyNewIntervals(const Arc &inArc, const std::vector<PetriEngine::Colored::VariableIntervalMap> &varMaps);

                void checkVarOnArc(const VariableModifierMap &varModifierMap, std::set<const Colored::Variable*> &diagonalVars, uint32_t placeId);

                void markVarPositions(const VariableModifierMap::mapped_type &varTerms, uint32_t placeId);

                void checkVarOnInputArcs(const std::unordered_map<uint32_t,VariableModifierMap> &placeVariableMap, const VariableModifierMap &preVarModifierMap, std::set<const Colored::Variable*> &diagonalVars, uint32_t placeId);

                void markSharedVars(const VariableModifierMap &preVarModifierMap, const VariableModifierMap &postVarModifierMap, uint32_t postPlaceId, uint32_t prePlaceId);
                void checkVarInGuard(const VariableModifierMap &preVarModifierMap, const std::set<const Colored::Variable*> &diagonalVars, uint32_t placeId);

                std::vector<VariableIntervalMap> prepareVariables(
                            const VariableModifierMap &varModifierMap,
                            const EquivalenceClass& eqClass, ArcExpression &expr, uint32_t placeId);

                bool findOverlap(const EquivalenceVec &equivalenceVec1,const EquivalenceVec &equivalenceVec2, uint32_t &overlap1, uint32_t &overlap2, EquivalenceClass &intersection);

                uint32_t _eq_id_counter = 0;

        };
    }
}

#endif