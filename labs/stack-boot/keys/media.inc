static mm179::Medium medium;
static FATFS fs;
static FIL file;
static bool loaded;
static bool usable;
static bool load(Rig &r,unsigned song=5) {
  if(!loaded){
  if (!select(r) || f_mount(&fs,"",1)!=FR_OK ||
      f_open(&file,"CROSS15.BIN",FA_READ|FA_WRITE)!=FR_OK) return false;
  if (!medium.mount({nullptr,unsigned(f_size(&file)),epoch,
    [](void*){return live()?epoch:uint32_t(0);},
    [](void*,uint32_t off,Byte*b,unsigned n){UINT k;return f_lseek(&file,off)==FR_OK && f_read(&file,b,n,&k)==FR_OK && k==n;},
    [](void*,uint32_t off,const Byte*b,unsigned n){UINT k;return f_lseek(&file,off)==FR_OK && f_write(&file,b,n,&k)==FR_OK && k==n;},
    [](void*){return f_sync(&file)==FR_OK;}})) return false;
  if(!install(true,{&medium,medium.sizes[0],medium.readGM}) ||
     !install(false,{&medium,medium.sizes[1],medium.readPocket}))return false;
  }
  if(!medium.live())return false;
  r.offset+=r.p.frame();
  r.p.~Engine();
  new (&r.p) Engine({nullptr,nullptr,nullptr,medium.store()});
  loaded=true;
  usable=r.p.open(song<5?medium.song(song):medium.current());
  for(unsigned i=0;i<6;i++) if(r.roles[i].generation){
    r.roles[i]={};
    r.change(101+i,Change::Attach);
  }
  r.painted[0]=r.painted[1]=false;
  return usable;
}
static bool save(Rig&r){
  if(!usable||!live()||!r.p.graph.muted())return false;
  auto sink=medium.begin();
  if(!sink.write)return false;
  auto n=r.p.save(sink,r.p.project.version()+medium.generation+1);
  return n && medium.commit(n);
}
}
