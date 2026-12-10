// Included by ZoneTriggeredAbilityPresentationSystem inside its namespace.
// Native ModifySunCostAnimation.OnStarted resolves a CardView even for deck
// cards. An absent view is a presentation-only no-op, not a missing rule record.
    using SunCostAnimationStartFn = void(*)(void*, const void*);
    inline SunCostAnimationStartFn originalSunCostAnimationStart = nullptr;
    inline BNM::Field<Obj*> sunCostAnimationMapper;
    inline BNM::Field<int> sunCostAnimationCardId;
    inline BNM::Method<Obj*> sunCostAnimationFindView;
    inline BNM::Method<void> sunCostAnimationComplete;
    inline BNM::Class sunCostAnimationViewType;
    inline BNM::Class sunCostAnimationBoardAbilityType;

    static void SunCostAnimationStartHook(void* self, const void* method) {
        auto* animation = static_cast<Obj*>(self);
        if (!animation) {
            originalSunCostAnimationStart(self, method);
            return;
        }
        auto* mapper = Core::Metadata::Bind(sunCostAnimationMapper, animation).Get();
        const int id = Core::Metadata::Bind(sunCostAnimationCardId, animation).Get();
        // The nongeneric GetViewObject returns null for a missing key
        // (RVA 0x1F1A2A8); the generic overload throws ViewMapException.
        // Do not infer frontend visibility from the ahead-of-replay model.
        if (!mapper || id < 0 ||
            !Core::Metadata::Bind(viewMapperViewMap, mapper).Get()) {
            originalSunCostAnimationStart(self, method);
            return;
        }
        auto* view = Core::Metadata::Bind(sunCostAnimationFindView, mapper)(id);
        // BNM::IsA does not reliably recognize managed interfaces. The
        // native CardView implementations are also valid stock targets.
        if (view && (IsMappedCardView(view) ||
                     BNM::IsA(view, sunCostAnimationBoardAbilityType) ||
                     BNM::IsA(view, sunCostAnimationViewType))) {
            originalSunCostAnimationStart(self, method);
            return;
        }
        // Native HandleComplete (RVA 0x1F8EA10) sets IsComplete and dispatches
        // CompleteSignal, without reading CardView or touching the model.
        // Use it only before this animation has begun any visual work.
        // Normal hand entry and queue-idle reconciliation read absolute stats.
        InvalidateCard(id);
        LOG_INFO("CustomComponents/SunCostAnimation/UNMAPPED_COMPLETE: card=%d mapper=%p view=%p",
                 id, mapper, view);
        Core::Metadata::Bind(sunCostAnimationComplete, animation)();
    }

    inline bool InstallSunCostAnimationGuard() {
        auto type = BNM::Class("PvZCards.Game", "ModifySunCostAnimation");
        auto mapperType = BNM::Class("PvZCards.Game", "EntityViewMapper");
        sunCostAnimationViewType = BNM::Class("PvZCards.Game", "CardView");
        sunCostAnimationBoardAbilityType = BNM::Class("PvZCards.Game", "BoardAbilityView");
        if (!type.IsValid() || !mapperType.IsValid() ||
            !sunCostAnimationBoardAbilityType.IsValid() ||
            !sunCostAnimationViewType.IsValid() || !viewMapperViewMap.IsValid())
            return false;
        sunCostAnimationMapper = type.GetField("<EntityViewMapper>k__BackingField");
        sunCostAnimationCardId = type.GetField("CardId");
        sunCostAnimationComplete = type.GetMethod("HandleComplete", 0).cast<void>();
        sunCostAnimationFindView = mapperType.GetMethod("GetViewObject",
            {std::string_view("entityId")}).cast<Obj*>();
        auto start = type.GetMethod("OnStarted", 0);
        const auto verified = [](const auto& m, std::uintptr_t rva) {
            return m.IsValid() && nativeIl2cppBase &&
                static_cast<std::uintptr_t>(m.GetOffset()) == nativeIl2cppBase + rva;
        };
        if (!sunCostAnimationMapper.IsValid() || !sunCostAnimationCardId.IsValid() ||
            !verified(start, 0x1F8E960) ||
            !verified(sunCostAnimationComplete, 0x1F8EA10) ||
            !verified(sunCostAnimationFindView, 0x1F1A2A8))
            return false;
        return Core::Hooks::Install(start, SunCostAnimationStartHook,
                                    originalSunCostAnimationStart);
    }
