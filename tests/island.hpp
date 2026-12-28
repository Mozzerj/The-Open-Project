// The range regression includes these island continuity checks.
// It samples survey cells and terrain seams through the production world functions.
void checkIsland() {
    using namespace top::range::island;
    auto west=Axis::split(-.25);
    CHECK(west.cell==-1 && west.local==255.75 && Axis::split(256).local==0);
    Plan plan;
    CHECK(plan.sites.size()==27 && plan.districts.size()==26 && plan.links.size()>=30 && plan.lakes.size()==3);
    for(auto& entry:plan.sites) {
        auto p=entry.second.p;
        CHECK(sample(plan,float(p.x),float(p.z)).metres>0);
    }
    CHECK(survey(plan,3070,-7740).submerged());
    CHECK(survey(plan,0,-9000).roadDistance==0);
    Stream stream;
    stream.request({-1,0},koivu::relief);
    stream.request({0,0},koivu::relief);
    auto a=stream.read({-1,0},true),b=stream.read({0,0},true);
    stream.release({-1,0});
    for(int i=0;i<=256;i+=2) CHECK(a->at(256,i)==b->at(0,i));
    std::vector<float> hill(81);
    hill[40]=1;
    rain(hill,9,15);
    float sum=0;
    for(auto h:hill) sum+=h;
    CHECK(std::abs(sum-1)<.0001f && hill[40]<1);
    Scene s(Scene::Layout::island,false);
    CHECK(s.world.terrain.contains(0,20000) && !s.world.terrain.contains(0,-6200) && s.world.forest->size()>9000);
    for(int z=-480;z<=480;z+=2)
        for(int x:{-16,16}) CHECK(koivu::node(x,z)==koivu::bed(x,z));
    CHECK(koivu::node(70,0)<-.92f);
    for(int x:{-1200,-514,514,2100}) {
        float height=s.world.terrain.ground(float(x),0);
        CHECK(std::abs(s.collision.trace({float(x),height+10,0},{0,-1,0},11)-10)<.001f);
    }
    Player walker;
    walker.feet={511,s.world.terrain.ground(511,0),0};
    walker.yaw=1.570796f;
    for(int i=0;i<200;++i) CHECK(s.world.tick(walker,{forward}));
    CHECK(walker.feet.x>516 && std::abs(walker.feet.y-s.world.terrain.ground(walker.feet.x,walker.feet.z))<.1f);
    // Two disconnected collision regions must work without a renderer.
    VehiclePhysics fleet;
    fleet.enabled=true;
    auto spawn=[&](float x){
        return Truck(VehicleType::direct,{x,s.world.terrain.ground(x,0)+1,0});
    };
    fleet.truck=Truck(VehicleType::direct,{2048,s.world.terrain.ground(2048,62)+1,62});
    fleet.truck.park=false;
    fleet.others.push_back(spawn(-2048));
    fleet.truck.running=true;
    for(int i=0;i<600;++i) fleet.step(s.world,{.throttle=.8f},{});
    CHECK(fleet.truck.body.pose.o.z>100);
    for(size_t i=0;i<fleet.size();++i) {
        auto p=fleet.at(i).body.pose.o;
        float clearance=p.y-s.world.terrain.ground(p.x,p.z);
        CHECK(clearance>.3f && clearance<1.5f);
    }
    Benchmark drive(s);
    for(int i=0;i<352;++i) drive.board(i);
    for(int i=0;i<240;++i) drive.drive(false,false,false);
    CHECK(drive.state.vehicles.truck.body.pose.o.z>-162);
    std::cout<<"PASS island cells, sediment balance, seams and BTR departure\n";
}
