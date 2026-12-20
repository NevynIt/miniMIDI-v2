// Compare the actual two-port Studio mixer on the same note, then change
// program under pedal. The two paths are centre mono in NIGHT 8.
{
    engine::Frame silence[64]{}, stereo[64]{};
    unsigned sounds[4]{};
    for (unsigned pc : {3u,0u,1u,2u}) {
        engine::reset();
        const auto key = uint8_t(pc==2 ? 36 : 69);
        engine::Midi on[] = {{1,12,192,uint8_t(pc),0},{1,9,144,key,94}};
        engine::Midi off[] = {{1,8,128,key,0}};
        unsigned hash=2166136261u,peak=0;
        for (int k=0;k<400;k++) {
            auto list=k==0 ? engine::Events(on) : k==160 ? engine::Events(off) : engine::Events{};
            assert(engine::process(silence,stereo,list));
            for(auto f:stereo) {
                assert(f.sample[0]==f.sample[1]);
                if(k>=312) assert(!f.sample[0]);
                peak=std::max(peak,unsigned(std::abs(int(f.sample[0]))));
                hash=(hash^uint16_t(f.sample[0]))*16777619u;
            }
        }
        assert(peak>100);
        for(auto old:sounds) assert(!old || hash!=old);
        sounds[pc]=hash;
        printf("R76 Studio PC%u %08x peak %u\n",pc,hash,peak);
    }
    engine::reset();
    engine::Midi hold[]={{1,11,176,64,127},{1,9,144,62,86},{1,8,128,62,0}};
    engine::Midi reed[]={{2,12,192,0,0},{2,9,144,69,90}};
    engine::Midi halo[]={{2,12,192,1,0},{2,9,144,72,97},{2,11,176,91,127}};
    engine::Midi stop[]={{4,0,0,0,0}};
    unsigned hash=2166136261u;
    for(int k=0;k<440;k++) {
        auto list=k==0 ? engine::Events(hold) : k==110 ? engine::Events(reed) :
            k==220 ? engine::Events(halo) : k==439 ? engine::Events(stop) : engine::Events{};
        assert(engine::process(silence,stereo,list));
        for(auto f:stereo) {
            hash=(hash^uint16_t(f.sample[0]))*16777619u;
            if(k==439) assert(!f.sample[0] && !f.sample[1]);
        }
    }
    printf("R76 Studio sustain and Ember %08x\n",hash);
    assert(studio::factory(0));
}
