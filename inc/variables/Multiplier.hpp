#pragma once
#include "variables/Resolver.hpp"
#include "core/NativeConstruction.hpp"
#include "variables/PreResetStats.hpp"
#include "variables/MultiplierPolicy.hpp"
#include "queries/LaneQueries.hpp"
#include "engine/ZoneChanges.hpp"
#include <mutex>
#include <map>
#include <tuple>
namespace CustomComponents::Variables {
struct VariableMultiplier:Obj {
    unsigned char inherited[0x10]{};Str* Expression=nullptr;Str* Aggregation=nullptr;Str* Owner=nullptr;
    BNM_CustomClass(VariableMultiplier,BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","VariableMultiplier","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","QueryMultiplier","EngineLib.dll").Build(),{});
    BNM_CustomField(Expression,BNM::Defaults::Get<Str*>(),"Expression");
    BNM_CustomField(Aggregation,BNM::Defaults::Get<Str*>(),"Aggregation");
    BNM_CustomField(Owner,BNM::Defaults::Get<Str*>(),"Owner");
    void DeepCopyFrom(Obj* source,Obj* instances){auto copy=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetMethod("DeepCopyFrom",2).cast<void>();if(copy.IsValid())copy[this](source,instances);auto* from=reinterpret_cast<VariableMultiplier*>(source);Reference(this,&Expression,from?from->Expression:nullptr);Reference(this,&Aggregation,from?from->Aggregation:nullptr);Reference(this,&Owner,from?from->Owner:nullptr);}
    void HandleReturnToPool(Obj* instances){Reference(this,&Expression,nullptr);Reference(this,&Aggregation,nullptr);Reference(this,&Owner,nullptr);auto reset=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetMethod("HandleReturnToPool",1).cast<void>();if(reset.IsValid())reset[this](instances);}
    void Construct(){Core::NativeConstruction::Base(this);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    BNM_CustomMethod(DeepCopyFrom,false,BNM::Defaults::Get<void>(),"DeepCopyFrom",BNM::Defaults::Get<Obj*>(),BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(HandleReturnToPool,false,BNM::Defaults::Get<void>(),"HandleReturnToPool",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
};
// No new payment state: all readings come from the existing Leveled.Value.
// Query and Divider are inherited from the native QueryMultiplier component.
struct LevelSpentMultiplier:Obj {
    unsigned char inherited[0x10]{};
    BNM_CustomClass(LevelSpentMultiplier,BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","LevelSpentMultiplier","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","QueryMultiplier","EngineLib.dll").Build(),{});
    void DeepCopyFrom(Obj* source,Obj* instances){auto copy=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetMethod("DeepCopyFrom",2).cast<void>();if(copy.IsValid())copy[this](source,instances);}
    void HandleReturnToPool(Obj* instances){auto reset=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetMethod("HandleReturnToPool",1).cast<void>();if(reset.IsValid())reset[this](instances);}
    void Construct(){Core::NativeConstruction::Base(this);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    BNM_CustomMethod(DeepCopyFrom,false,BNM::Defaults::Get<void>(),"DeepCopyFrom",BNM::Defaults::Get<Obj*>(),BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(HandleReturnToPool,false,BNM::Defaults::Get<void>(),"HandleReturnToPool",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
};
inline std::optional<int> LevelSpentFactor(Obj* spec,Context c){
    if(!spec || !c.model)return {};
    auto field=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetField("Query").cast<Obj*>();
    if(!field.IsValid())return {};
    Obj* query=field[spec].Get();
    Obj* owner=nullptr;
    if(query){
        QueryScope scope(c);
        auto owners=scope.Find(query);
        if(owners.size()!=1)return {};
        owner=owners.front();
    }else owner=Find(c.model,c.source);
    return Level::ReadLevelValue(owner);
}
// Query ownership retains the old aggregation semantics. PrimaryTarget deliberately
// selects the ONE recipient of the current runtime effect; a separate runtime
// effect is generated for each selected primary card by the stock creator.
// A death-triggered effect may be evaluated after the source loses LaneElement.
// LastLane is stock game state and retains its actual former lane. Never infer
// a location from the event target or from a displayed card definition.
// A dying source may no longer carry either LaneElement or LastLane when
// its death-triggered multiplier executes. Capture its REAL lane before stock
// removal, keyed by match generation and entity ID (no inferred location).
inline std::optional<int> LastKnownOrder(Obj* model,Obj* entity){
    if(auto current=Queries::LaneTopology::Order(model,entity))return current;
    if(!entity)return {};
    if(auto lane=Engine::ZoneChanges::FormerLane(model,Engine::Match::Id(entity)))
        if(auto order=Queries::LaneTopology::Order(model,Find(model,*lane)))return order;
    // Use the game's own LastLane lookup first; it accounts for the source
    // losing LaneElement while a death effect is being resolved.
    static auto lastLane=BNM::Class("PvZCards.Engine.Components","LastLane").GetMethod("GetLastLaneId",1).cast<int>();
    if(lastLane.IsValid()){
        const int laneId=lastLane[static_cast<Obj*>(nullptr)](entity);
        if(laneId>=0){
            if(auto order=Queries::LaneTopology::Order(model,Find(model,laneId)))return order;
        }
    }
    Obj* last=Engine::EntityAccess::Component(entity,"LastLane");
    static auto laneField=BNM::Class("PvZCards.Engine.Components","LastLane").GetField("LaneId").cast<int>();
    if(!last || !laneField.IsValid())return {};
    return Queries::LaneTopology::Order(model,Find(model,laneField[last].Get()));
}
inline std::optional<int> CurrentOrLastLaneDistance(Obj* model,Obj* source,Obj* target){
    auto a=LastKnownOrder(model,source),b=LastKnownOrder(model,target);
    return a && b?std::optional<int>(std::abs(*a-*b)):std::nullopt;
}
// The pure policy owns owner/aggregation validation. Keep managed query
// evaluation here: QueryScope must use the active native effect context.
inline std::vector<Obj*> ResolveOwners(MultiplierPolicy::OwnerMode mode,
                                       MultiplierPolicy::Aggregation aggregation,
                                       Obj* query, Context c) {
    using MultiplierPolicy::OwnerMode;
    if (!c.model || !MultiplierPolicy::ValidSelection(
            mode, aggregation, query != nullptr, c.target >= 0)) return {};

    if (mode == OwnerMode::PrimaryTarget) {
        if (auto* card = Find(c.model, c.target)) return {card};
        return {};
    }
    if (mode == OwnerMode::Query || (mode == OwnerMode::Default && query)) {
        QueryScope scope(c);
        return scope.Find(query);
    }
    if (auto* card = Find(c.model, c.source)) return {card};
    return {};
}

// Log changes per live effect/recipient, not the first N calls of a process.
// No managed references are stored, and AI evaluations produce no traces.
inline void TraceEvaluation(Context c,const std::string& expression,const char* status,
                            const std::string& owners,std::optional<int> factor){
    if(Core::Performance::aiDepth || !c.model)return;
    using Key=std::tuple<int,int,std::string>;
    static thread_local Core::ModelRegistry::Token model=0;
    static thread_local std::map<Key,std::string> previous;
    const auto token=Core::ModelRegistry::Identify(c.model,true);
    if(model!=token){model=token;previous.clear();}
    auto key=Key{c.effect,c.target,expression};
    auto value=std::string(status)+"/"+owners+"/"+(factor?std::to_string(*factor):"undefined");
    auto found=previous.find(key);if(found!=previous.end() && found->second==value)return;
    if(previous.size()>=4096)previous.clear();
    previous[key]=value;
    LOG_INFO("CustomComponents/Variables/EVALUATION: effect=%d source=%d recipient=%d expression=%s status=%s owners=[%s] factor=%d valid=%d",
        c.effect,c.source,c.target,expression.c_str(),status,owners.c_str(),factor.value_or(0),int(bool(factor)));
}
inline std::optional<int> VariableFactor(VariableMultiplier* spec, Context c) {
    if (!spec || !c.model) return {};
    static const auto field = BNM::Class("PvZCards.Engine.Components", "QueryMultiplier")
                     .GetField("Query").cast<Obj*>();
    if (!field.IsValid()) return {};
    Obj* query = Core::Metadata::Bind(field,static_cast<Obj*>(spec)).Get();

    const auto ownerMode = MultiplierPolicy::ParseOwner(Text(spec->Owner, ""));
    const auto aggregation = MultiplierPolicy::ParseAggregation(
        Text(spec->Aggregation, "Single"));
    const auto expression=Text(spec->Expression);
    if (!MultiplierPolicy::ValidSelection(ownerMode,aggregation,query!=nullptr,c.target>=0)){
        TraceEvaluation(c,expression,query?"invalid-selection-query-present":"invalid-selection-query-missing",Text(spec->Owner,"")+"/"+Text(spec->Aggregation,"Single"),{});
        return {};
    }
    std::vector<Obj*> owners;
    const bool queryOwner=ownerMode==MultiplierPolicy::OwnerMode::Query ||
        (ownerMode==MultiplierPolicy::OwnerMode::Default && query);
    if(queryOwner){
        std::optional<std::vector<Obj*>> selected;
        auto queryError=BNM::TryInvoke([&]{QueryScope scope(c);selected=scope.FindChecked(query);});
        if(queryError.IsValid()){TraceEvaluation(c,expression,"query-exception",{},{});return {};}
        if(!selected){TraceEvaluation(c,expression,"query-unavailable",{},{});return {};}
        owners=std::move(*selected);
        if(owners.empty()){
            auto result=MultiplierPolicy::EmptyQueryResult(aggregation);
            TraceEvaluation(c,expression,"empty-query",{},result);
            return result;
        }
    }else owners=ResolveOwners(ownerMode,aggregation,query,c);
    if (!MultiplierPolicy::ValidOwnerCount(aggregation, owners.size())){
        TraceEvaluation(c,expression,"invalid-owner-count",{},{});return {};
    }

    // A primary target uses the recipient of this one runtime effect, not the
    // trigger target; retain last-known-lane support for dying source cards.
    const bool primaryTargetOwner = ownerMode == MultiplierPolicy::OwnerMode::PrimaryTarget;
    const bool continuous=Engine::EntityAccess::Component(Find(c.model,c.effect),"Continuous")!=nullptr;
    std::string evaluated;
    MultiplierPolicy::Accumulator result(aggregation);
    bool undefined=false;
    for (Obj* owner : owners) {
        auto lookup = [&](std::string_view name) -> std::optional<Value> {
            if (name == "LaneDistance" && primaryTargetOwner) {
                const auto distance = CurrentOrLastLaneDistance(
                    c.model, Find(c.model, c.source), owner);
                if (!distance) {
                    static std::atomic<unsigned> laneSamples{0};
                    if (laneSamples.fetch_add(1) < 40) {
                        auto* origin = Find(c.model, c.source);
                        LOG_WARN("CustomComponents/Variables/LANE_DISTANCE_CONTEXT: effect=%d source=%d sourceExists=%d sourceLaneValid=%d target=%d targetLaneValid=%d",
                            c.effect, c.source, int(origin != nullptr),
                            int(bool(LastKnownOrder(c.model, origin))), c.target,
                            int(bool(LastKnownOrder(c.model, owner))));
                    }
                }
                return distance ? std::optional<Value>(Value{Kind::Int, {*distance}})
                                : std::nullopt;
            }
            if(executingBeforeTriggers){
                if(auto captured=PreResetStats::Read(c.model,owner,name)){
                    return *captured?std::optional<Value>(Value{Kind::Int,{**captured}}):std::nullopt;
                }
            }
            // Triggered effects and their heralds inherit the event's frozen
            // variables. Continuous multipliers must always read live state.
            auto value=c.runtime && !continuous && !executingBeforeTriggers
                ?ReadExpression(c.model,owner,name):Read(c.model,owner,name);
            if(value)return value;
            // A bare stat name need not be registered as a variable.
            if (auto stat = Engine::CardStatValues::Read(owner, name))
                return Value{Kind::Int, {*stat}};
            return {};
        };
        auto number = Expressions::Evaluate(expression, lookup);
        if(!Core::Performance::aiDepth){
            if(!evaluated.empty())evaluated+=",";
            evaluated+=std::to_string(Engine::Match::Id(owner))+":"+(number?std::to_string(*number):"undefined");
        }
        if (!number){
            undefined=true;
            if(Core::Performance::aiDepth)return {};
        }else result.Add(*number);
    }
    if(undefined){TraceEvaluation(c,expression,"undefined-expression",evaluated,{});return {};}
    auto factor=result.Result();
    TraceEvaluation(c,expression,factor?"ok":"invalid-result",evaluated,factor);
    return factor;
}

inline int(*originalSpecific)(Obj*,Obj*,Obj*,Obj*,int,const void*)=nullptr;
static int Specific(Obj* self,Obj* multiplier,Obj* entity,Obj* effect,int context,const void* method){
    if(!multiplier || !multiplier->klass || !multiplier->klass->name)return originalSpecific(self,multiplier,entity,effect,context,method);
    const std::string_view name=multiplier->klass->name;
    if(name!="VariableMultiplier" && name!="LevelSpentMultiplier")return originalSpecific(self,multiplier,entity,effect,context,method);
    static const auto field=BNM::Class("PvZCards.Core.Systems.Utilities","MultiplierCalculator").GetField("<Model>k__BackingField").cast<Obj*>();
    if(!field.IsValid())return 0;
    const int linkedSource=Source(entity);
    Context c{Core::Metadata::Bind(field,self).Get(),linkedSource>=0?linkedSource:Field(effect,"SourceId"),
        Field(effect,"TargetId"),Engine::Match::Id(entity),effect};
    c.source=ResolveSource(c.model,c.source,c.effect,c.target);
    const auto factor=name=="LevelSpentMultiplier"?LevelSpentFactor(multiplier,c):
        VariableFactor(reinterpret_cast<VariableMultiplier*>(multiplier),c);
    if(name=="VariableMultiplier"){
        static std::atomic<unsigned> samples{0};
        if(samples.fetch_add(1)<80) LOG_INFO("CustomComponents/Variables/MULTIPLIER: effectEntity=%d source=%d recipient=%d factor=%d valid=%d expression=%s",
            c.effect,c.source,c.target,factor.value_or(0),int(bool(factor)),
            Text(reinterpret_cast<VariableMultiplier*>(multiplier)->Expression).c_str());
    }
    return factor.value_or(0);
}
inline std::optional<int> BindingFactor(Context c,Obj* entity){
    Obj* multiplier=Engine::EntityAccess::Component(entity,"VariableMultiplier");std::optional<int> n;
    if(multiplier)n=VariableFactor(reinterpret_cast<VariableMultiplier*>(multiplier),c);
    else if((multiplier=Engine::EntityAccess::Component(entity,"LevelSpentMultiplier")))n=LevelSpentFactor(multiplier,c);
    else if((multiplier=Engine::EntityAccess::Component(entity,"QueryMultiplier"))){auto field=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetField("Query").cast<Obj*>();QueryScope scope(c);n=int(scope.Find(field[multiplier].Get()).size());}
    else return 1;
    if(!n)return {};static const auto dividerField=BNM::Class("PvZCards.Engine.Components","Multiplier").GetField("Divider").cast<int>();if(!dividerField.IsValid())return {};int divider=Core::Metadata::Bind(dividerField,multiplier).Get();if(!divider)divider=1;std::int64_t value=std::int64_t(*n)/divider;return value>=INT32_MIN && value<=INT32_MAX?std::optional<int>(int(value)):std::nullopt;
}
// The native serializer normally populates inherited Query. If it omitted
// that field on an injected derived class, deserialize the authored object
// using the same native reference deserializer; never substitute an all-entity query.
inline void RestoreAuthoredQuery(Obj* serializer,Obj* object,Obj* properties){
    if(!serializer || !object || !object->klass || !object->klass->name)return;
    auto name=std::string_view(object->klass->name);
    if(name!="VariableMultiplier" && name!="LevelSpentMultiplier")return;
    auto field=BNM::Class("PvZCards.Engine.Components","QueryMultiplier").GetField("Query").cast<Obj*>();
    if(!field.IsValid() || field[object].Get())return;
    Obj* authored=Bridge::DictionaryValue(properties,"Query");if(!authored)return;
    // Only a serialized query envelope is eligible for recovery.
    if(!Bridge::DictionaryValue(authored,"$type"))return;
    auto deserialize=BNM::Class("PvZCards.Core.Serialization","ReferenceTypeDeserializer").GetMethod("Deserialize",1).cast<Obj*>();
    if(!deserialize.IsValid())return;
    Obj* query=nullptr;
    auto error=BNM::TryInvoke([&]{query=deserialize[serializer](authored);});
    bool restored=!error.IsValid() && query && BNM::Class(query).GetMethod("Matches",2).IsValid() && Core::ManagedRuntime::SetReference(object,field,query);
    LOG_INFO("CustomComponents/Variables/QUERY_RESTORE: type=%s restored=%d",object->klass->name,int(restored));
}
inline bool InitializeMultiplier(){using K=Bridge::FieldKind;
    continuousMultiplier=BindingFactor;
    auto base=BNM::Class("PvZCards.Engine.Components","QueryMultiplier");
    return CustomComponentRegistry::Register({"VariableMultiplier","PvZCards.Engine.Components","EngineLib.dll","QueryMultiplier","PvZCards.Engine.Components","EngineLib.dll"}) &&
        Core::ComponentLifecycle::Patch(BNM::Class("PvZCards.Engine.Components","VariableMultiplier"),base) &&
        Bridge::Register("PvZCards.Engine.Components","VariableMultiplier","PvZCards.Engine.Components","QueryMultiplier",{{"Expression",K::String},{"Aggregation",K::String},{"Owner",K::String}},false) &&
        CustomComponentRegistry::Register({"LevelSpentMultiplier","PvZCards.Engine.Components","EngineLib.dll","QueryMultiplier","PvZCards.Engine.Components","EngineLib.dll"}) &&
        Core::ComponentLifecycle::Patch(BNM::Class("PvZCards.Engine.Components","LevelSpentMultiplier"),base) &&
        // The single existing native hook services VariableMultiplier and LevelSpentMultiplier.
        Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems.Utilities","MultiplierCalculator").GetMethod("CalculateMultiplierSpecificValue",4),Specific,originalSpecific) &&
        Bridge::afterNativeProperties.Add(RestoreAuthoredQuery);
}
}
