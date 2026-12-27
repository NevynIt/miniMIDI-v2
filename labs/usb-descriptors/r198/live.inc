  return pcm;
}
extern "C" void note(int key,int velocity) {
  if (velocity) attack(key,velocity);
  else for(auto& a:v) if(a.note==key) a.down=false;
}
extern "C" int16_t *next() {
  block(pcm);
  return pcm;
}
