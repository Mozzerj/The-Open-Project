// The range test includes these crew and vehicle regressions.
// It drives the same vehicle adapter as the client to exercise suspension and controls.
// Included by the native Ridge test to exercise the same linked adapter.
void checkVehicles() {
    namespace rig=top::range::infantry;
    Scene scene(Scene::Layout::grid,false);
    auto& w=scene.world;
    auto& sight=scene.collision;
    CHECK(w.vehicles && w.externalCamera);
    auto approach=[](CharacterMotion& m,float side) {
        m.feet={1+1.8f*side,0,23.45f};
        m.yaw=-side*rig::pi*.5f;
        m.pitch=-.54f;
    };
    for(bool bot:{false,true}) {
        RangeState state(nullptr,true);
        auto& truck=state.vehicles.truck;
        auto handle=state.actors.handle(rig::guardId);
        int host=state.actors.get(rig::guardId).host;
        auto guard=state.actors.motion(host);
        approach(guard,bot ? 1 : -1);
        state.actors.relocate(host,guard,w);
        approach(state.player,bot ? -1 : 1);
        auto step=[&](Input driver={},Input passenger={}) {
            rig::MotionOrder order{handle,bot ? driver : passenger};
            CHECK(state.tick(w,sight,bot ? passenger : driver,{&order,1}));
        };
        Input enter,ride,leave;
        enter.use={{Truck::id},Action::drive,state.inventory.revision};
        ride.use={{Truck::id},Action::ride,state.inventory.revision};
        leave.use={{Truck::id},Action::leave,state.inventory.revision};
        auto stale=enter;
        ++stale.use.revision;
        step(stale);
        CHECK(!truck.occupants[0]);
        step(enter,ride);
        CHECK(truck.occupants[0]==(bot ? host : Store::player));
        CHECK(truck.occupants[1]==(bot ? Store::player : host));
        CHECK(state.player.seated && state.actors.motion(host).seated && truck.mass>2160);
        Input start;
        start.drive.range=start.drive.pressure=start.drive.lock=true;
        step({},start);
        CHECK(truck.running && !truck.park && !truck.low);
        step(start);
        CHECK(truck.running && !truck.park && truck.soft && truck.low && truck.locked);
        Input drive;
        drive.keys=forward;
        for(int i=0;i<130;++i) step(drive);
        CHECK(truck.speed()>2 && truck.body.pose.o.z>24 && truck.fuel<74);
        CHECK(truck.wheels[0].contact && truck.wheels[3].contact);
        step(leave,leave);
        CHECK(state.player.seated && state.actors.motion(host).seated);
        for(int i=0;i<190 && truck.speed()>.2f;++i) step({back});
        CHECK(truck.speed()<.6f);
        step(leave,leave);
        CHECK(!state.player.seated && !state.actors.motion(host).seated && truck.park);
        CHECK(state.tick(w,sight,{reset}));
        CHECK(state.vehicles.truck==Truck{});
    }
    {
        RangeState ai(nullptr,true);
        ReplayTape tape;
        int host=ai.actors.get(rig::guardId).host;
        int n=0;
        auto order=[&](Input input) {
            rig::MotionOrder cmd{ai.actors.handle(rig::guardId),input};
            CHECK(ai.tick(w,sight,{},{&cmd,1}));
            tape.record({},ai,{&cmd,1});
            ++n;
        };
        for(Vec target:{Vec{3.7f,0,13.55f},Vec{2.8f,0,23.45f}}) {
            auto m=ai.actors.motion(host);
            Vec d=target-m.feet;
            order({0,int((std::atan2(d.x,-d.z)-m.yaw)/.0022f),0});
            for(int i=0;i<480 && rig::length(target-ai.actors.motion(host).feet)>.32f;++i) order({forward});
            for(int i=0;i<32;++i) order({});
        }
        auto m=ai.actors.motion(host);
        order({0,int((-.5f*rig::pi-m.yaw)/.0022f),int((m.pitch+.54f)/.0022f)});
        Input enter;
        enter.use={{Truck::id},Action::drive,ai.inventory.revision};
        order(enter);
        CHECK(ai.vehicles.truck.occupants[0]==host);
        Input start;
        start.drive.throttle=.2f;
        order(start);
        for(int i=0;i<150;++i) order({forward});
        CHECK(ai.vehicles.truck.speed()>3 && tape.verify(w,sight,ai,n));
    }
    RangeState cargo(nullptr,true);
    cargo.objects=w.initial;
    cargo.objects[0].center={.4f,.36f,20.1f};
    cargo.player.feet={1.7f,0,19.5f};
    cargo.player.yaw=rig::pi;
    cargo.player.pitch=-.4f;
    Input load;
    load.use={{Truck::id},Action::loadCase,cargo.inventory.revision};
    auto stock=cargo.inventory;
    CHECK(cargo.tick(w,sight,load));
    CHECK(cargo.objects[0].secured && cargo.vehicles.truck.cargo==0 && cargo.inventory==stock);
    load.use.action=Action::unloadCase;
    CHECK(cargo.tick(w,sight,load));
    CHECK(!cargo.objects[0].secured && cargo.vehicles.truck.cargo<0 && cargo.inventory==stock);
    RangeState shot(nullptr,true);
    shot.flight.launch({1,1.29f,27},{0,0,-680});
    CHECK(shot.tick(w,sight,{}));
    CHECK(shot.vehicles.truck.condition[1]<1 && shot.vehicles.truck.condition[0]==1);
    VehiclePhysics a,b;
    a.enabled=b.enabled=true;
    DriveInput command;
    command.ignition=command.parking=true;
    command.throttle=1;
    bool lifted=false;
    for(int i=0;i<630;++i) {
        a.step(w,command,{});
        b.step(w,command,{});
        CHECK(a==b);
        command.ignition=command.parking=false;
        for(int j=0;j<a.truck.spec().count;++j) lifted|=!a.truck.wheels[j].contact;
    }
    CHECK(lifted && a.truck.gear>=2 && a.truck.body.pose.o.z>70);
    Soil sample;
    sample.area=w.soilArea;
    for(auto spec:{utility,carrier}) {
        float load=spec.dryKg*9.81f/spec.count;
        auto contact=[&](bool soft) {
            ContactPatch patch{{0,0,53},{0,0,1},spec.patchLength(load,soft),spec.width,load,0,.01f};
            return Road::sample(patch.at,&sample,patch.pressure());
        };
        CHECK(spec.patchLength(load,true)>spec.patchLength(load,false));
        CHECK(contact(true).grip>contact(false).grip && contact(true).resistance<contact(false).resistance);
    }
    a.truck.condition[1]=0;
    a.step(w,command,{});
    CHECK(!a.truck.running);
    VehiclePhysics reverse;
    reverse.enabled=true;
    DriveInput reversePedal;
    reversePedal.reverse=true;
    reversePedal.ignition=reversePedal.parking=true;
    reverse.step(w,reversePedal,{});
    reversePedal.ignition=reversePedal.parking=false;
    reversePedal.steer=.5f;
    for(int i=0;i<140;++i) reverse.step(w,reversePedal,{});
    CHECK(reverse.truck.direction==-1);
    CHECK(reverse.truck.body.pose.o.z<22.5f && std::abs(reverse.truck.body.pose.z.x)>.005f);
    RangeState replay(nullptr,true);
    ReplayTape tape;
    int ticks=0;
    auto tick=[&](Input input) {
        CHECK(replay.tick(w,sight,input));
        tape.record(input,replay);
        ++ticks;
    };
    auto& m=replay.player;
    // Walk normally from spawn, then look at the driver's door.
    for(Vec dest:{Vec{0,0,19.7f},Vec{2.95f,0,19.7f},Vec{2.8f,0,23.45f}}) {
        for(int i=0;i<32;++i) tick({});
        Vec toward=dest-m.feet;
        tick({0,int((std::atan2(toward.x,-toward.z)-m.yaw)/.0022f),0});
        for(int i=0;i<340 && rig::length(dest-m.feet)>.32f;++i) tick({forward});
        CHECK(rig::length(dest-m.feet)<.36f);
    }
    for(int i=0;i<32;++i) tick({});
    tick({0,int((-.5f*rig::pi-m.yaw)/.0022f),int((m.pitch+.54f)/.0022f)});
    Input use;
    use.use={{Truck::id},Action::drive,replay.inventory.revision};
    tick(use);
    CHECK(m.seated);
    Input ignite;
    ignite.drive.throttle=.2f;
    tick(ignite);
    for(int i=0;i<950 && replay.health.wounds.empty();++i) tick({forward});
    CHECK(replay.vehicles.truck.condition[0]<1 && !replay.health.wounds.empty());
    CHECK(!replay.soil.tiles.empty());
    CHECK(tape.verify(w,sight,replay,ticks));
    std::cout<<"PASS 4x4, shared drivers, seats, cargo, drivetrain, suspension and repeatability\n";
}

void checkFinland() {
    Scene scene(Scene::Layout::finland,false);
    auto& w=scene.world;
    CHECK(w.forest && w.forest->size()>1000 && scene.mesh.empty());
    CHECK(w.daylight.sample(90000)==18.5f);
    RangeState state;
    state.initialise(w);
    auto step=[&](Input in){ CHECK(state.tick(w,scene.collision,in)); };
    step({});
    auto& v=state.vehicles.truck;
    CHECK(!state.actors.active && v.spec().count==8 && v.spec().secondSteer>0);
    CHECK(w.soilArea.material(0,-166)==SurfaceType::gravel);
    CHECK(w.soilArea.material(13,-166)==SurfaceType::snow);
    auto wait=[&](int ticks) { while(ticks--) step({}); };
    auto aim=[&](Vec target) {
        auto d=v.body.pose.point(target)-state.player.camera();
        state.player.yaw=std::atan2(d.x,-d.z);
        state.player.seatLook=state.player.yaw-vehicleYaw(v);
        state.player.pitch=std::atan2(d.y,std::hypot(d.x,d.z));
    };
    auto use=[&](Action action,int mount) {
        auto hit=state.interactionHit(w,scene.collision);
        auto choices=vehicleOptions(v,state.objects,state.player,hit);
        CHECK(choices.index(action)>=0 && choices.target.mount==mount);
        Input in;
        in.use={choices.target,action,state.inventory.revision};
        step(in);
    };
    auto approach=[&] {
        state.player.feet={2.78f,state.soil.ground(2.78f,-166),-165.79f};
        aim({1.33f,.80f,.21f});
    };
    // Every station must be reachable from its aisle and relinquish control.
    for(int i=0;i<v.spec().capacity;++i) {
        auto& m=state.player;
        auto p=v.spec().seats[i];
        m.cabin=true;
        m.deck=i<2 ? landing(2+i) : i==2 ? Vec{.59f,.04f,.81f} :
               i==3 ? Vec{-.42f,.04f,1.24f} : Vec{p.x>0 ? .75f : -.75f,.04f,p.z};
        CHECK(floorSpace(m.deck,v.spec()));
        step({});
        aim(p-Vec{0,.36f,0});
        use(stationAction(v.spec().role(i)),i);
        CHECK(m.seated && v.seat(Store::player)==i);
        if(i==2) {
            Input turn;
            turn.mx=50;
            turn.keys=forward;
            step(turn);
            CHECK(v.turretYaw<0 && v.park && !v.occupants[0]);
        }
        use(Action::standUp,-1);
        CHECK(m.cabin && v.seat(Store::player)==-1);
        step({reset});
    }
    // Both controllers can issue commands concurrently. A previously valid
    // seat request cannot evict the winner or confer driving authority.
    for(int delay:{0,1}) {
        Scene grid(Scene::Layout::grid,false);
        RangeState shared(nullptr,true);
        auto& truck=shared.vehicles.truck;
        truck=Truck(VehicleType::btr80,{1,1.033f,23});
        auto h=shared.actors.handle(infantry::guardId);
        int id=shared.actors.get(infantry::guardId).host;
        auto bot=shared.actors.motion(id);
        auto advance=[&](Input human,Input order){
            infantry::MotionOrder cmd{h,order};
            CHECK(shared.tick(grid.world,grid.collision,human,{&cmd,1}));
        };
        auto& human=shared.player;
        human.cabin=bot.cabin=true;
        human.deck={.83f,.04f,1.52f};
        bot.deck={.19f,.04f,1.52f};
        shared.actors.relocate(id,bot,grid.world);
        advance({},{});
        if(delay) advance({},{});
        auto look=[&](CharacterMotion& who,Vec target) {
            auto d=truck.body.pose.point(target)-who.camera();
            who.yaw=std::atan2(d.x,-d.z);
            who.seatLook=who.yaw-vehicleYaw(truck);
            who.pitch=std::atan2(d.y,std::hypot(d.x,d.z));
        };
        bot=shared.actors.motion(id);
        look(bot,{.5f,.58f,2.03f});
        look(human,{.5f,.58f,2.03f});
        shared.actors.relocate(id,bot,grid.world);
        Input drive;
        drive.use={{Truck::id,Site::none,0},Action::drive,shared.inventory.revision};
        advance(drive,drive);
        if(!delay) {
            CHECK(truck.occupants[0]==id && !human.seated && shared.lastTransfer==Result::busy);
            advance(drive,{});
            CHECK(truck.occupants[0]==id && truck.driving.owner==id);
            continue;
        }
        CHECK(truck.occupants[0]==Store::player && !shared.actors.motion(id).seated);
        auto before=shared.actors.motion(id).deck;
        for(int i=0;i<95;++i) advance({forward},{});
        bot=shared.actors.motion(id);
        CHECK(truck.speed()>.5f && bot.deck==before);
        CHECK(infantry::length(bot.feet-truck.body.pose.point(before))<.001f);
        look(bot,{-.5f,.58f,2.03f});
        shared.actors.relocate(id,bot,grid.world);
        Input command;
        command.use={{Truck::id,Site::none,1},Action::commander,shared.inventory.revision};
        advance({},command);
        CHECK(truck.occupants[1]==id);
    }
    CHECK(v.spec().capacity==10 && v.spec().walkable);
    approach();
    Input invalid;
    invalid.use={{Truck::id},Action::drive,state.inventory.revision};
    step(invalid);
    CHECK(!state.player.seated && !v.running);
    use(Action::swing,0);
    wait(52);
    use(Action::lowerStep,0);
    wait(52);
    use(Action::climbIn,0);
    CHECK(state.player.boarding.portal==0);
    Input cancel;
    cancel.emergency=true;
    step(cancel);
    CHECK(!state.player.aboard() && !v.climbing[0]);
    approach();
    use(Action::climbIn,0);
    wait(99);
    aim({1.27f,.80f,.21f});
    auto exit=v.body.pose.point({2.28f,0,.21f});
    w.solids.push_back({exit-Vec{.26f,1.5f,.26f},exit+Vec{.26f,.8f,.26f}});
    use(Action::climbOut,0);
    CHECK(state.player.cabin && state.player.boarding.portal<0);
    w.solids.pop_back();
    use(Action::climbOut,0);
    wait(98);
    CHECK(!state.player.aboard());
    auto board=[&] {
        approach();
        use(Action::climbIn,0);
        wait(98);
        CHECK(state.player.cabin && !state.player.seated && !v.climbing[0]);
        aim({.78f,.84f,2});
        for(int i=0;i<145;++i) step({forward});
        CHECK(state.player.deck.z>1.35f);
        aim({.5f,.58f,2.03f});
        use(Action::drive,0);
        CHECK(state.player.seated && v.running && !state.player.cabin);
    };
    board();
    wait(90);
    for(auto& wheel:v.wheels) CHECK(wheel.contact);
    use(Action::standUp,-1);
    CHECK(!state.player.seated && state.player.cabin && !v.occupants[0]);
    aim({.50f,1.18f,2.03f});
    use(Action::openHatch,2);
    wait(52);
    use(Action::climbOut,2);
    wait(165);
    CHECK(!state.player.aboard() && !v.touches(state.player.feet,1.8f));
    step({reset});
    CHECK(state.player.feet==w.start && !state.actors.active && v.type==VehicleType::btr80);
    CHECK(!v.panels[0].opened && !v.panels[1].opened && !v.panels[2].opened);
    approach();
    use(Action::swing,0);
    wait(52);
    use(Action::lowerStep,0);
    wait(52);
    board();
    for(int i=0;i<525;++i) step({forward});
    CHECK(v.body.pose.o.z>-151 && v.speed()>1 && !state.soil.tiles.empty());
    Soil copy;
    copy.area=w.soilArea;
    CHECK(copy.restore(state.soil.save()) && copy==state.soil);
    Benchmark benchmark(scene);
    for(int i=0;i<600;++i) benchmark.step();
    for(int i=0;i<352;++i) benchmark.board(i);
    for(int i=0;i<100;++i) benchmark.drive();
    const auto& vehicle=benchmark.state.vehicles.truck;
    CHECK(benchmark.state.player.seated && vehicle.soft && vehicle.locked && vehicle.low);
    CHECK(workStats.wheelCount==8 && vehicle.speed()>0);
    std::cout<<"PASS Finland crew, 8x8 drive and soil persistence"<<std::endl;
}
