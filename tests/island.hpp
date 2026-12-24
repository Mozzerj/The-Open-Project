// The range regression includes these island continuity checks.
// It samples survey cells and terrain seams through the production world functions.
void checkIsland() {
    using namespace top::range::island;
    auto west=Axis::split(-.25);
    CHECK(west.cell==-1 && west.local==255.75 && Axis::split(256).local==0);
    Plan plan;
    CHECK(plan.sites.size()==22 && plan.links.size()>=30 && plan.lakes.size()==3);
    for(auto& entry:plan.sites) {
        auto p=entry.second.p;
        CHECK(sample(float(p.x),float(p.z)).metres>0);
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
    CHECK(s.world.terrain.limit==510 && s.world.forest->size()>9000);
    for(int z=-480;z<=480;z+=2)
        for(int x:{-16,16}) CHECK(koivu::node(x,z)==koivu::bed(x,z));
    CHECK(koivu::node(70,0)<-.92f);
    Benchmark drive(s);
    for(int i=0;i<352;++i) drive.board(i);
    for(int i=0;i<240;++i) drive.drive(false,false,false);
    CHECK(drive.state.vehicles.truck.body.pose.o.z>-162);
    std::cout<<"PASS island cells, sediment balance, seams and BTR departure\n";
}
