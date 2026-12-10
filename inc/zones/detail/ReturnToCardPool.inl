// Included by the sole ReturnCardToPlayersDeckSystem hook owner.
inline bool TransferToPool(Obj* system,Obj* effect,int route){
    namespace P=Components::ReturnToCardPool;
    using Engine::Match::Id;
    const bool powers=route==P::Superpower;
    Obj* model=systemModel[system].Get();const int id=effectTargetId[effect].Get();
    Obj* card=FindEntity(model,id);Obj* owner=FindComponent(card,"Owner");
    if(!card || !FindComponent(card,"Card") || !owner)return false;
    const int playerId=ownerId[owner].Get();Obj* player=FindEntity(model,playerId);if(!player)return false;
    Obj* handAssoc=FindComponent(player,"HandAssociation"),*discardAssoc=FindComponent(player,"DiscardPileAssociation");
    Obj* hand=handAssoc?FindEntity(model,handAssociationId[handAssoc].Get()):nullptr;
    Obj* pile=discardAssoc?FindEntity(model,discardAssociationId[discardAssoc].Get()):nullptr;
    auto laneIds=BNM::Class("PvZCards.Engine.Components","LaneElement").GetField("LaneIds").cast<MonoList<int>*>();
    auto laneOf=[&](){auto* element=FindComponent(card,"LaneElement");auto* ids=element && laneIds.IsValid()?laneIds[element].Get():nullptr;return Engine::EntityAccess::Valid(ids)&&ids->size==1?ids->items->m_Items[0]:-1;};
    const int lane=laneOf();const bool inHand=HandContains(hand,id),inDiscard=DiscardContains(pile,id),inLane=lane>=0 && FindComponent(FindEntity(model,lane),"Lane");
    if(int(inHand)+int(inDiscard)+int(inLane)!=1 || (route==P::Hand&&!inHand) || (powers&&!inDiscard))return false;
    Obj* poolEntity=Engine::CardPoolAccess::Get(model,playerId,powers);Obj* pool=FindComponent(poolEntity,"OrderedCardPool");
    if(!pool || !FindComponent(poolEntity,powers?"SuperpowerPool":"Deck"))return false;
    auto contains=BNM::Class("PvZCards.Engine.Components","OrderedCardPool").GetMethod("ContainsCardEntity",1).cast<bool>();
    if(!contains.IsValid() || contains[pool](id))return false;
    auto systemType=BNM::Class("PvZCards.Core.Systems","ReturnCardToPlayersDeckSystem");
    auto service=[&](const char* field){auto f=systemType.GetField(field).cast<Obj*>();return f.IsValid()?f[system].Get():nullptr;};
    auto instances=Engine::Match::Instances(card);
    auto powerService=powers?Engine::Match::Service(instances,BNM::Class("PvZCards.Core.Systems.Utilities","SuperpowerPoolModifier")):nullptr;
    Obj* modifier=powers?(powerService?powerService->Get():nullptr):service("<DeckModifier>k__BackingField");
    Obj* sourceModifier=inLane?service("<LaneModifier>k__BackingField"):inHand?systemHandModifier[system].Get():systemDiscardPileModifier[system].Get();
    Obj* resetter=powers?nullptr:service("<CardResetter>k__BackingField");
    if(!modifier || !sourceModifier || (!powers&&!resetter))return false;
    auto add=BNM::Class(modifier).GetMethod("AddCardAt",3).cast<void>();
    auto undo=BNM::Class(modifier).GetMethod("RemoveCard",2).cast<void>();
    auto remove=BNM::Class(sourceModifier).GetMethod(inLane?"RemoveCardFromLane":"RemoveCard",inLane?1:2).cast<void>();
    auto reset=BNM::Class("PvZCards.Core.Systems.Utilities","CardResetter").GetMethod("Reset",1).cast<void>();
    auto record=systemType.GetMethod("RecordHistory",2).cast<void>();
    if(!add.IsValid() || !undo.IsValid() || !remove.IsValid() || (!powers&&(!reset.IsValid()||!record.IsValid())))return false;
    const int poolId=Id(poolEntity),fromId=inLane?lane:Id(inHand?hand:pile);
    const int guid=Engine::BoardPlacement::Guid(card);
    if(poolId<0 || fromId<0 || guid<0)return false;
    Core::ManagedRuntime::Root cardRoot(card),poolRoot(pool),sourceRoot(inLane?FindEntity(model,lane):inHand?hand:pile);
    if(!cardRoot.Get() || !poolRoot.Get() || !sourceRoot.Get())return false;
    auto sourceContains=[&](){return inLane?laneOf()>=0:inHand?HandContains(hand,id):DiscardContains(pile,id);};
    auto rollback=[&](){if(sourceContains() && contains[pool](id))BNM::TryInvoke([&]{undo[modifier](id,poolId);});};
    const auto inserted=BNM::TryInvoke([&]{add[modifier](card,pool,route<=2?route:2);});
    if(inserted.IsValid() || !contains[pool](id)){rollback();return false;}
    const auto removed=BNM::TryInvoke([&]{if(inLane)remove[sourceModifier](id);else if(inHand)remove[sourceModifier](hand,card);else remove[sourceModifier](id,fromId);});
    if(removed.IsValid() || sourceContains() || !contains[pool](id)){rollback();LOG_ERR("CustomComponents/PoolTransfer: incomplete card=%d route=%d",id,route);return false;}
    // Discard-to-superpowers already passed the stock discard reset. Other routes follow stock deck reset.
    bool stockRecorded=false;
    if(!powers){auto err=BNM::TryInvoke([&]{record[system](effect,poolId);});stockRecorded=!err.IsValid();auto resetError=BNM::TryInvoke([&]{reset[resetter](card);});if(resetError.IsValid())LOG_ERR("CustomComponents/PoolTransfer: reset failed card=%d",id);}
    History::Record fact;fact.kind=History::Kind::ZoneTransfer;fact.visual=History::VisualPolicy::NoVisual;
    fact.entityId=id;fact.ownerId=playerId;fact.from=inLane?History::Origin::Lane:inHand?History::Origin::Hand:History::Origin::DiscardPile;fact.to=powers?History::Origin::Pool:History::Origin::Deck;
    fact.fromZoneId=fromId;fact.toZoneId=poolId;fact.payload=History::TransferPayload{id,fromId,poolId,-1,-1,playerId,guid,-1,false,stockRecorded};
    History::Writer::Commit(std::move(fact),model,instances);Engine::SimulationChanges::Changed(model);
    if(route==P::Hand){
        auto definition=BNM::Class("PvZCards.Engine","Effect").GetField("EffectEntityId").cast<int>();
        auto* descriptor=definition.IsValid()?FindComponent(FindEntity(model,definition[effect].Get()),"ReturnFromHandToDeckEffectDescriptor"):nullptr;
        auto* trigger=descriptor?reinterpret_cast<P::ReturnFromHandToDeckEffectDescriptor*>(descriptor)->OnSuccessTrigger:nullptr;
        if(trigger){const auto name=trigger->str();if(!name.empty())CustomTriggerSystem::FireInModel(name.c_str(),effect,model);}
    }
    CC_DIAG("CustomComponents/PoolTransfer: card=%d from=%d to=%d route=%d",id,fromId,poolId,route);return true;
}
