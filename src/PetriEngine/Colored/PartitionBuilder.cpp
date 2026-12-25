#include "PetriEngine/Colored/PartitionBuilder.h"
#include "PetriEngine/Colored/OutputIntervalVisitor.h"
#include "PetriEngine/Colored/RestrictVisitor.h"
#include "PetriEngine/Colored/ArcIntervalVisitor.h"
#include <numeric>
#include <chrono>



namespace PetriEngine {
    namespace Colored {

        PartitionBuilder::PartitionBuilder(const std::vector<Transition> &transitions, const std::vector<Place> &places)
        : PartitionBuilder(transitions, places, nullptr){
        }

        PartitionBuilder::PartitionBuilder(const std::vector<Transition> &transitions, const std::vector<Place> &places,
            const std::vector<Colored::ColorFixpoint> *placeColorFixpoints)
        : _transitions(transitions), _places(places), _inQueue(_places.size(), false), _partition(places.size())
        , _fixed_point(placeColorFixpoints) {

        }

        void PartitionBuilder::printPartion() const {
            for(size_t i = 0; i < _partition.size(); ++i){
                if (_places[i].skipped) continue;
                auto& equivalenceVec = _partition[i];
                std::cout << "Partition for place " << *_places[i].name << "(" << i << ")" << std::endl;
                std::cout << "Diag variables: (";
                for(auto daigPos : equivalenceVec.getDiagonalTuplePositions()){
                    std::cout << daigPos << ",";
                }
                std::cout << ")" << std::endl;
                for (const auto &equivalenceClass : equivalenceVec.getEquivalenceClasses()){
                    std::cout << equivalenceClass.toString() << std::endl;

                }
                std::cout << "Diagonal " << equivalenceVec.isDiagonal() << std::endl << std::endl;;
            }
        }

        void PartitionBuilder::init(const std::unordered_map<uint32_t, std::set<uint32_t>>& queryColors) {
            //Instantiate partitions
            for(uint32_t i = 0; i < _places.size(); i++){
                const PetriEngine::Colored::Place& place = _places[i];
                if (place.skipped) continue;
                EquivalenceClass fullClass = EquivalenceClass(++_eq_id_counter, place.type);
                if(_fixed_point != nullptr){
                    fullClass.setIntervalVector((*_fixed_point)[i].constraints);
                } else {
                    fullClass.addInterval(place.type->getFullInterval());
                }
                _partition[i].push_back_Eqclass(fullClass);
                for(uint32_t j = 0; j < place.type->productSize(); j++){
                    _partition[i].push_back_diagonalTuplePos(false);
                }
          
                _partition[i].setDiagonal(place.inhibitor > 0 ||
                    queryColors.count(i) != 0);
                _placeQueue.push_back(i);
                _inQueue[i] = true;
            }
        }

        bool PartitionBuilder::compute(int32_t timeout, const std::unordered_map<uint32_t, std::set<uint32_t>>& queryColors) {
            const auto start = std::chrono::high_resolution_clock::now();
            _deadline = start + std::chrono::seconds(timeout);
            _interrupted = false;
            init(queryColors);
            handleLeafTransitions();
            auto end = std::chrono::high_resolution_clock::now();

            while(!_placeQueue.empty() && !_interrupted && timeout > 0 && std::chrono::duration_cast<std::chrono::seconds>(end - start).count() < timeout){
                auto placeId = _placeQueue.back();
                _placeQueue.pop_back();
                _inQueue[placeId] = false;

                bool allPositionsDiagonal = true;
                for(auto diag : _partition[placeId].getDiagonalTuplePositions()){
                    if(!diag){
                        allPositionsDiagonal = false;
                        break;
                    }
                }

                if(allPositionsDiagonal || _partition[placeId].getEquivalenceClasses().size() >=
                    _partition[placeId].getEquivalenceClasses().back().type()->size(_partition[placeId].getDiagonalTuplePositions())){
                    _partition[placeId].setDiagonal(true);
                }
                for(auto transitionId : _places[placeId]._pre){
                    handleTransition(transitionId, placeId);
                }
                end = std::chrono::high_resolution_clock::now();
            }
            if(_placeQueue.empty() && !_interrupted)
            {
                end = std::chrono::high_resolution_clock::now();
                _computed = true;
                _time = (std::chrono::duration_cast<std::chrono::microseconds>(end - start).count())*0.000001;
                assignColorMap(_partition);
            }
            else
            {
                _computed = false;
                //The unfinished classes must not be used when unfolding
                _partition.assign(_places.size(), EquivalenceVec());
            }
            return _computed;
        }

        void PartitionBuilder::assignColorMap(std::vector<EquivalenceVec> &partition) const{
            for(size_t pi = 0; pi < partition.size(); ++pi){
                if (_places[pi].skipped) continue;

                auto& eqVec = partition[pi];
                if(eqVec.isDiagonal()){
                    continue;
                }

                const ColorType *colorType = _places[pi].type;
                for(uint32_t i = 0; i < colorType->size(); i++){
                    const Color *color = &(*colorType)[i];
                    eqVec.addColorToEqClassMap(color);
                }
            }
        }

        void PartitionBuilder::handleTransition(uint32_t transitionId, uint32_t postPlaceId){
            const PetriEngine::Colored::Transition &transition = _transitions[transitionId];
            const Arc* postArc;
            bool arcFound = false;
            for(const auto& outArc : transition.output_arcs){
                if(outArc.place == postPlaceId){
                    postArc = &outArc;
                    arcFound = true;
                    break;
                }
            }

            if(!arcFound){
                return;
            }

            handleTransition(transition, postPlaceId, postArc);
        }

        //Check if a variable appears more than once on the arc, either in several terms
        //(e.g. 1'(a,b) + 1'(a,c)) or at several positions of one tuple (e.g. 1'(a,a))
        //If the place does not have a product colortype mark the whole place as diagonal, otherwise only the positions
        void PartitionBuilder::checkVarOnArc(const VariableModifierMap &varModifierMap, std::set<const Colored::Variable*> &diagonalVars, uint32_t placeId){
            for(const auto &varModMap : varModifierMap){
                std::vector<uint32_t> positions;
                for(const auto &map : varModMap.second){
                    for(auto position : map){
                        positions.push_back(position.first);
                    }
                }
                if(positions.size() > 1) {
                    diagonalVars.insert(varModMap.first);
                    if(_partition[placeId].getEquivalenceClasses().back().type()->productSize() == 1){
                        if(!_partition[placeId].isDiagonal()) addToQueue(placeId);
                        _partition[placeId].setDiagonal(true);
                    } else {
                        for(auto pos : positions){
                            markPosition(placeId, pos);
                        }
                    }
                }
            }
        }

        //Add only the part of the interval that is not covered yet. This is a precaution: addInterval replaces
        //overlapping intervals by their bounding box, which can contain colors of other classes
        static void addUncovered(interval_vector_t &intervals, const interval_t &interval, const std::vector<bool> &diagonalPositions){
            std::vector<interval_t> uncovered{interval};
            for(const auto &covered : intervals){
                std::vector<interval_t> remaining;
                for(auto &part : uncovered){
                    if(!part.intersects(covered)){
                        remaining.push_back(std::move(part));
                        continue;
                    }
                    for(auto &rest : part.getSubtracted(covered, diagonalPositions)){
                        remaining.push_back(std::move(rest));
                    }
                }
                uncovered = std::move(remaining);
            }
            for(const auto &part : uncovered){
                intervals.addInterval(part);
            }
        }

        //Give all diagonal positions the full interval
        static void widenDiagonalPositions(interval_vector_t &intervals, const std::vector<bool> &diagonalPositions, const ColorType *type){
            const auto fullInterval = type->getFullInterval();
            interval_vector_t widened;
            for(auto interval : intervals){
                for(uint32_t i = 0; i < interval.size(); i++){
                    if(diagonalPositions[i]) interval[i] = fullInterval[i];
                }
                addUncovered(widened, interval, diagonalPositions);
            }
            intervals = std::move(widened);
        }

        //Mark a tuple position as diagonal in the place and handle the place again
        //Diagonal positions are ignored when a color is looked up in the equivalence classes, so classes
        //that were separated by this position may now overlap. Rebuild them so that they are disjoint again
        void PartitionBuilder::markPosition(uint32_t placeId, uint32_t position){
            auto& partition = _partition[placeId];
            if(partition.isDiagonal() || partition.getDiagonalTuplePositions()[position]) return;
            partition.setDiagonalTuplePosition(position, true);
            addToQueue(placeId);

            //Start from a single class with all the colors and split it by each of the old classes
            const auto& diagonalPositions = partition.getDiagonalTuplePositions();
            const auto *type = partition.getEquivalenceClasses().back().type();
            interval_vector_t allColors;
            EquivalenceVec oldClasses;
            oldClasses.setDiagonalTuplePositions(diagonalPositions);
            for(const auto &eqClass : partition.getEquivalenceClasses()){
                auto intervals = eqClass.intervals();
                widenDiagonalPositions(intervals, diagonalPositions, type);
                for(const auto &interval : intervals){
                    addUncovered(allColors, interval, diagonalPositions);
                }
                oldClasses.push_back_Eqclass(EquivalenceClass(++_eq_id_counter, type, std::move(intervals)));
            }

            EquivalenceVec rebuilt;
            rebuilt.setDiagonalTuplePositions(diagonalPositions);
            rebuilt.push_back_Eqclass(EquivalenceClass(++_eq_id_counter, type, std::move(allColors)));
            partition = std::move(rebuilt);
            splitPartition(std::move(oldClasses), placeId);
        }

        //Mark all positions that a variable occupies on an arc, in any of the terms of the arc,
        //as diagonal in the connected place
        //If the place does not have a product colortype mark the whole place as diagonal
        void PartitionBuilder::markVarPositions(const VariableModifierMap::mapped_type &varTerms, uint32_t placeId){
            auto& partition = _partition[placeId];
            if(partition.isDiagonal()) return;
            if(partition.getEquivalenceClasses().back().type()->productSize() == 1){
                partition.setDiagonal(true);
                addToQueue(placeId);
                return;
            }
            for(const auto &term : varTerms){
                for(const auto &position : term){
                    markPosition(placeId, position.first);
                }
            }
        }

        //Check if the variables on this preArc also appear on other preArcs for the transition
        //and mark them as diagonal if they do
        void PartitionBuilder::checkVarOnInputArcs(const std::unordered_map<uint32_t,VariableModifierMap> &placeVariableMap, const VariableModifierMap &preVarModifierMap, std::set<const Colored::Variable*> &diagonalVars, uint32_t placeId){
            for(const auto &placeVariables : placeVariableMap){
                for(const auto &preVar : preVarModifierMap){
                    const auto otherVar = placeVariables.second.find(preVar.first);
                    if(otherVar != placeVariables.second.end()){
                        diagonalVars.insert(preVar.first);
                        markVarPositions(preVar.second, placeId);
                        markVarPositions(otherVar->second, placeVariables.first);
                    }
                }
            }
        }

        //Check if the preArc share variables with the postArc and mark diagonal if the
        //variable positions are diagonal in the post place
        void PartitionBuilder::markSharedVars(const VariableModifierMap &preVarModifierMap, const VariableModifierMap &postVarModifierMap, uint32_t postPlaceId, uint32_t prePlaceId){
            for(const auto &preVar : preVarModifierMap){
                const auto postVar = postVarModifierMap.find(preVar.first);
                if(postVar == postVarModifierMap.end()) continue;

                bool diagonal = _partition[postPlaceId].isDiagonal();
                for(const auto &term : postVar->second){
                    for(const auto &position : term){
                        diagonal = diagonal || _partition[postPlaceId].getDiagonalTuplePositions()[position.first];
                    }
                }
                if(diagonal){
                    markVarPositions(preVar.second, prePlaceId);
                }
            }
        }

        //Check if any of the variables on the preArc was part of a diagonal constraint in the guard
        void PartitionBuilder::checkVarInGuard(const VariableModifierMap &preVarModifierMap, const std::set<const Colored::Variable*> &diagonalVars, uint32_t placeId){
            for(const auto &preVar : preVarModifierMap){
                if(diagonalVars.count(preVar.first)){
                    markVarPositions(preVar.second, placeId);
                }
            }
        }

        //Check if we have marked all positions in the product type of the place as diagonal
        //and mark the whole place as diagonal if it is the case
        bool PartitionBuilder::checkTupleDiagonal(uint32_t placeId){
            bool allPositionsDiagonal = true;
            for(auto diag : _partition[placeId].getDiagonalTuplePositions()){
                if(!diag){
                    allPositionsDiagonal = false;
                    break;
                }
            }

            if(allPositionsDiagonal){
                _partition[placeId].setDiagonal(true);
                addToQueue(placeId);
                return true;
            }
            return false;
        }

        bool PartitionBuilder::checkDiagonal(uint32_t placeId){
            if(_partition[placeId].isDiagonal()){
                addToQueue(placeId);
                return true;
            }
            return false;
        }

        void PartitionBuilder::applyNewIntervals(const Arc &inArc, const std::vector<PetriEngine::Colored::VariableIntervalMap> &varMaps){
            //Retrieve the intervals for the current place,
            //based on the intervals from the postPlace, the postArc, preArc and guard
            auto outIntervals = OutputIntervalVisitor::intervals(*inArc.expr, varMaps);
            EquivalenceVec newEqVec;
            for(auto& intervalTuple : outIntervals){
                intervalTuple.simplify();
                widenDiagonalPositions(intervalTuple, _partition[inArc.place].getDiagonalTuplePositions(), _partition[inArc.place].getEquivalenceClasses().back().type());
                EquivalenceClass newEqClass(++_eq_id_counter, _partition[inArc.place].getEquivalenceClasses().back().type(), std::move(intervalTuple));
                newEqVec.push_back_Eqclass(std::move(newEqClass));
            }
            newEqVec.setDiagonalTuplePositions(_partition[inArc.place].getDiagonalTuplePositions());

            //If the prePlace has not been marked as diagonal, then split the current partitions based on the new intervals
            if(splitPartition(std::move(newEqVec), inArc.place)){
                addToQueue(inArc.place);
            }
            _partition[inArc.place].mergeEqClasses();
        }

        //Collect the terms of a sum, also inside a scalar product as the weights do not matter here
        static void collectTerms(const ArcExpression_ptr &expr, std::vector<ArcExpression_ptr> &terms){
            if(const auto *sum = dynamic_cast<const AddExpression*>(expr.get())){
                for(const auto &term : *sum){
                    collectTerms(term, terms);
                }
            } else if(const auto *product = dynamic_cast<const ScalarProductExpression*>(expr.get())){
                collectTerms(product->child(), terms);
            } else {
                terms.push_back(expr);
            }
        }

        void PartitionBuilder::handleTransition(const Transition &transition, const uint32_t postPlaceId, const Arc *postArc) {
            VariableModifierMap varModifierMap;
            PositionVariableMap varPositionMap;
            std::set<const PetriEngine::Colored::Variable *> postArcVars;
            std::set<const PetriEngine::Colored::Variable *> guardVars;
            std::set<const Colored::Variable*> diagonalVars;

            Colored::VariableVisitor::get_variables(*postArc->expr, postArcVars, varPositionMap, varModifierMap, true);

            checkVarOnArc(varModifierMap, diagonalVars, postPlaceId);

            if(transition.guard != nullptr){
                Colored::VariableVisitor::get_variables(*transition.guard, guardVars);
            }
            // we have to copy here, the following loop has the *potential* to modify _partition[postPlaceId]
            const std::vector<Colored::EquivalenceClass> placePartition = _partition[postPlaceId].getEquivalenceClasses();

            //The terms of the arc can produce colors of different equivalence classes, so handle each term on its own
            std::vector<ArcExpression_ptr> terms;
            collectTerms(postArc->expr, terms);

            bool constantHandled = false;
            for(const auto &term : terms){
                VariableModifierMap termModifierMap;
                PositionVariableMap termPositionMap;
                std::set<const PetriEngine::Colored::Variable *> termVars;
                Colored::VariableVisitor::get_variables(*term, termVars, termPositionMap, termModifierMap, true);

                //Partition each of the equivalence classes
                for(const auto &eqClass : placePartition){
                    //Terms without variables do not restrict the input places, so one of them is enough
                    if(termVars.empty() && constantHandled) break;
                    //There can be many terms and classes, so the time limit is also checked here
                    if(std::chrono::high_resolution_clock::now() >= _deadline){
                        _interrupted = true;
                        return;
                    }

                    auto varMaps = prepareVariables(termModifierMap, eqClass, *term, postPlaceId);
                    if(termVars.empty()) constantHandled = !varMaps.empty();

                    //If there are variables in the guard, that doesn't come from the postPlace
                    //we give them the full interval
                    for(auto& varMap : varMaps){
                        for(auto* var : guardVars){
                            if(varMap.count(var) == 0){
                                varMap[var].addInterval(var->colorType->getFullInterval());
                            }
                        }
                    }
                    if(transition.guard != nullptr){
                        Colored::RestrictVisitor::restrict(*transition.guard, varMaps, diagonalVars);
                    }

                    handleInArcs(transition, diagonalVars, varModifierMap, varMaps, postPlaceId);
                }
            }
        }

        void PartitionBuilder::handleInArcs(const Transition &transition, std::set<const Colored::Variable*> &diagonalVars, const VariableModifierMap &postVarModifierMap, const std::vector<PetriEngine::Colored::VariableIntervalMap> &varMaps, uint32_t postPlaceId){
            std::unordered_map<uint32_t,VariableModifierMap> placeVariableMap;
            for(const auto &inArc : transition.input_arcs){
                //Hack to avoid considering dot places
                if(_places[inArc.place].type == ColorType::dotInstance()){
                    _partition[inArc.place].setDiagonal(true);
                }

                const bool alreadyDiagonal = _partition[inArc.place].isDiagonal();
                VariableModifierMap preVarModifierMap;
                PositionVariableMap preVarPositionMap;
                std::set<const PetriEngine::Colored::Variable *> preArcVars;
                Colored::VariableVisitor::get_variables(*inArc.expr, preArcVars, preVarPositionMap, preVarModifierMap, true);
                //Variables shared with a place that is already diagonal must still be marked in the other places
                checkVarOnInputArcs(placeVariableMap, preVarModifierMap, diagonalVars, inArc.place);
                placeVariableMap[inArc.place] = preVarModifierMap;
                if(alreadyDiagonal) continue;
                if(checkDiagonal(inArc.place)) continue;

                markSharedVars(preVarModifierMap, postVarModifierMap, postPlaceId, inArc.place);
                if(checkDiagonal(inArc.place)) continue;
                checkVarOnArc(preVarModifierMap, diagonalVars, inArc.place);
                if(checkDiagonal(inArc.place)) continue;

                checkVarInGuard(preVarModifierMap, diagonalVars, inArc.place);
                if(checkDiagonal(inArc.place)) continue;

                _partition[inArc.place].mergeEqClasses();
                if(_partition[inArc.place].getEquivalenceClasses().size() >=
                    _partition[inArc.place].getEquivalenceClasses().back().type()->size(_partition[inArc.place].getDiagonalTuplePositions())){
                    _partition[inArc.place].setDiagonal(true);
                    continue;
                }

                if(checkTupleDiagonal(inArc.place)){
                    continue;
                }

                applyNewIntervals(inArc, varMaps);
            }
        }

        void PartitionBuilder::addToQueue(uint32_t placeId){
            if(!_inQueue[placeId]){
                _placeQueue.push_back(placeId);
                _inQueue[placeId] = true;
            }
        }


        //Split the classes of the place by the given classes
        //Returns true only if a class was really split, otherwise places in a cycle would be handled forever
        bool PartitionBuilder::splitPartition(PetriEngine::Colored::EquivalenceVec equivalenceVec, uint32_t placeId){
            bool split = false;
            if(_partition.empty()){
                _partition[placeId] = equivalenceVec;
            } else {
                EquivalenceClass intersection(++_eq_id_counter);
                uint32_t ecPos1 = 0, ecPos2 = 0;
                while(findOverlap(equivalenceVec, _partition[placeId], ecPos1, ecPos2, intersection)) {
                    const auto &ec1 = equivalenceVec.getEquivalenceClasses()[ecPos1];
                    const auto &ec2 = _partition[placeId].getEquivalenceClasses()[ecPos2];
                    const auto rightSubtractEc = ec1.subtract(++_eq_id_counter, ec2, equivalenceVec.getDiagonalTuplePositions());
                    const auto leftSubtractEc = ec2.subtract(++_eq_id_counter, ec1, _partition[placeId].getDiagonalTuplePositions());

                    equivalenceVec.erase_Eqclass(ecPos1);
                    _partition[placeId].erase_Eqclass(ecPos2);
                    if(!intersection.isEmpty()){
                        _partition[placeId].push_back_Eqclass(intersection);
                        intersection.clear();
                    }
                    if(!leftSubtractEc.isEmpty()){
                        _partition[placeId].push_back_Eqclass(leftSubtractEc);
                        split = true;
                    }
                    if(!rightSubtractEc.isEmpty()){
                        equivalenceVec.push_back_Eqclass(rightSubtractEc);
                    }
                }
            }
            return split;
        }

        bool PartitionBuilder::findOverlap(const EquivalenceVec &equivalenceVec1, const EquivalenceVec &equivalenceVec2, uint32_t &overlap1, uint32_t &overlap2, EquivalenceClass &intersection) {
            for(uint32_t i = 0; i < equivalenceVec1.getEquivalenceClasses().size(); i++){
                for(uint32_t j = 0; j < equivalenceVec2.getEquivalenceClasses().size(); j++){
                    const auto &ec = equivalenceVec1.getEquivalenceClasses()[i];
                    const auto &ec2 = equivalenceVec2.getEquivalenceClasses()[j];

                    auto intersectingEc = ec.intersect(++_eq_id_counter, ec2);
                    if(!intersectingEc.isEmpty()){
                        overlap1 = i;
                        overlap2 = j;
                        intersection = intersectingEc;
                        return true;
                    }
                }
            }
            return false;
        }

        std::vector<VariableIntervalMap>
        PartitionBuilder::prepareVariables(
                    const VariableModifierMap &varModifierMap,
                    const EquivalenceClass& eqClass, ArcExpression &expr, uint32_t placeId){
            std::vector<VariableIntervalMap> varMaps;
            varMaps.emplace_back();
            std::unordered_map<uint32_t, ArcIntervals> placeArcIntervals;
            ColorFixpoint postPlaceFixpoint;
            postPlaceFixpoint.constraints = eqClass.intervals();
            ArcIntervals newArcInterval(varModifierMap);

            ArcIntervalVisitor::intervals(expr, newArcInterval, postPlaceFixpoint);
            placeArcIntervals[placeId] = std::move(newArcInterval);
            _interval_generator.getVarIntervals(varMaps, placeArcIntervals);

            return varMaps;
        }

        void PartitionBuilder::handleLeafTransitions(){
            for(uint32_t i = 0; i < _transitions.size(); i++){
                const Transition &transition = _transitions[i];
                if (transition.skipped) continue;
                if(transition.output_arcs.empty() && !transition.input_arcs.empty()){
                    handleTransition(transition, transition.input_arcs.back().place, &transition.input_arcs.back());
                }
            }
        }
    }
}
