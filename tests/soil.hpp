// The range test includes these checks for deformation and replay.
// It applies known contact loads to real soil tiles and compares the changed state.
void checkSoil() {
    SoilColumn shallow{SurfaceType::grass,SurfaceType::dirt,.02f,.03f,0,true};
    auto dry=shallow.resolve(0,80);
    CHECK(dry.depth<=.05f && dry.strength>materials()[int(SurfaceType::grass)].strength);
    shallow.wetness=1;
    auto soaked=shallow.resolve(0,80);
    CHECK(soaked.moisture==1 && soaked.strength<dry.strength && soaked.grip<dry.grip && soaked.drag>dry.drag);
    CHECK(shallow.resolve(.021f,80).grip==shallow.layer(SurfaceType::dirt).grip);
    SoilNode stop;
    for(int i=0;i<50;++i) Soil::compress(stop,soaked,1600,.2f,4);
    CHECK(stop.depth>0 && stop.depth<=50 && stop.packing && stop.churn);
    Scene scene(Scene::Layout::grid,false);
    auto w=scene.world;
    Soil s;
    s.area=w.soilArea;
    w.terrain.soil=&s;
    auto press=[&](Vec p,float load,float slip) {
        s.submit({p,{0,0,1},.26f,.28f,load,slip,.07f});
        s.commit();
    };
    press({0,0,10},12000,4);
    CHECK(s.tiles.empty());
    press({0,0,60},5500,0);
    CHECK(s.changed.contains(3) && s.changed.contains(6));
    float first=s.ground(0,60);
    CHECK(first<0 && std::abs(s.ground(0,59.9999f)-first)<.001f);
    press({0,0,60},5500,3);
    CHECK(s.ground(0,60)<first && s.sample({0,0,60}).churn>0);
    CHECK(std::max(s.ground(.2f,60),s.ground(.3f,60))>0 && std::max(s.ground(-.2f,60),s.ground(-.3f,60))>0);
    CHECK(std::abs(s.trace({0,2,60},{0,-1,0},4,0)-(2-w.terrain.ground(0,60)))<.001f);
    // Vertical load compacts soil without inventing shear. Spinning at
    // the same load breaks down the surface and reduces available grip.
    Soil compact=s,spun=s;
    Vec point{0,0,60};
    for(int i=0;i<10;++i) {
        compact.submit({point,{0,0,1},.26f,.28f,5500,0,.07f});
        spun.submit({point,{0,0,1},.26f,.28f,5500,4,.07f});
        compact.commit();
        spun.commit();
    }
    CHECK(compact.sample(point).packing>s.sample(point).packing);
    CHECK(compact.sample(point).churn==s.sample(point).churn);
    CHECK(spun.sample(point).churn>compact.sample(point).churn);
    CHECK(Road::sample(point,&spun,90).grip<Road::sample(point,&compact,90).grip);
    auto saved=s.save();
    Soil restored;
    restored.area=w.soilArea;
    CHECK(restored.restore(saved) && restored==s && restored.save()==saved);
    saved.pop_back();
    CHECK(!restored.restore(saved) && restored==s);
    for(int i=0;i<32;++i) press({0,0,60},16000,5);
    CHECK(s.ground(0,60)>=-.241f);
    // A moving player and an ordered guard leave separate prints.
    RangeState walkers(nullptr,true);
    walkers.player.feet={-1,0,57};
    auto id=walkers.actors.handle(infantry::guardId);
    auto host=walkers.actors.get(infantry::guardId).host;
    auto m=walkers.actors.motion(host);
    m.feet={1,0,57};
    m.yaw=0;
    walkers.actors.relocate(host,m,scene.world);
    infantry::MotionOrder walk{id,{forward}};
    for(int i=0;i<85;++i) CHECK(walkers.tick(scene.world,scene.collision,{forward},{&walk,1}));
    for(int side:{-1,1}) {
        bool print=false;
        for(int j=540;j<570;++j) for(int x=-2;x<=2;++x)
            print|=walkers.soil.ground(float(side)+x*.1f,j*.1f)<0;
        CHECK(print);
    }
    CHECK(walkers.health.vitals.exertion>0 && walkers.actors.patient(host)->vitals.exertion>0);
    CHECK(walkers.tick(scene.world,scene.collision,{reset}) && walkers.soil.tiles.empty());
    // A concentrated load settles on its own footprint.
    walkers.objects.push_back({{8,.26f,64},{.08f,.1f,.08f}});
    auto& weight=walkers.objects.back();
    weight.kg=65;
    weight.flags=movable;
    for(int i=0;i<170;++i) CHECK(walkers.tick(scene.world,scene.collision,{}));
    CHECK(walkers.soil.ground(8,64)<-.01f && weight.center.y<.1f);
    // Same throttle input, different axle loads, no scripted stuck flag.
    auto trial=[&](float load) {
        Soil ground;
        ground.area=w.soilArea;
        auto level=w;
        level.terrain.soil=&ground;
        VehiclePhysics physics;
        physics.enabled=true;
        auto& truck=physics.truck;
        truck.body.pose.o={8,.89f,64};
        truck.weigh({},load);
        truck.running=true;
        truck.park=false;
        for(int i=0;i<450;++i) {
            physics.step(level,{i<300 ? 0.f : 1.f},{});
            ground.commit();
        }
        int depth=0;
        for(auto& [key,tile]:ground.tiles) for(auto& [offset,n]:tile.nodes) depth=std::max(depth,n.depth);
        CHECK(truck.body.pose.o.y<.8f && std::abs(truck.body.pose.o.z-64)<.6f && depth>200);
        return depth;
    };
    auto empty=trial(0);
    auto loaded=trial(550);
    CHECK(loaded>empty);
    std::cout<<"PASS deformation, edge continuity, soil replay data, infantry, objects and bogging "
             <<empty<<" / "<<loaded<<" mm\n";
}
