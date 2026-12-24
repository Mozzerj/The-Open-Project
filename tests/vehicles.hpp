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
    CHECK(Road::sample({0,0,53},true,&sample).grip>Road::sample({0,0,53},false,&sample).grip);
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
    auto use=[&](Action a) {
        Input in;
        in.use.target.host=Truck::id;
        in.use.revision=state.inventory.revision;
        in.use.action=a;
        step(in);
    };
    auto approach=[&] {
        state.player.feet={2.35f,state.soil.ground(2.35f,-166),-166};
        state.player.yaw=-1.57f;
    };
    approach();
    use(Action::drive);
    CHECK(state.player.seated && v.running);
    for(int i=0;i<90;++i) step({});
    for(auto& wheel:v.wheels) CHECK(wheel.contact);
    use(Action::leave);
    CHECK(!state.player.seated && !v.touches(state.player.feet,1.8f));
    step({reset});
    CHECK(state.player.feet==w.start && !state.actors.active && v.type==VehicleType::btr80);
    approach();
    use(Action::drive);
    for(int i=0;i<525;++i) step({forward});
    CHECK(v.body.pose.o.z>-151 && v.speed()>1 && !state.soil.tiles.empty());
    Soil copy;
    copy.area=w.soilArea;
    CHECK(copy.restore(state.soil.save()) && copy==state.soil);
    std::cout<<"PASS Finland crew, 8x8 drive and soil persistence"<<std::endl;
}
