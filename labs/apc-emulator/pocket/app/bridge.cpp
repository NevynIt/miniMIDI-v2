#include "session.hpp"
#include <jni.h>
#define JNI(name) Java_org_minimidi_portable_Synth_##name
extern "C" JNIEXPORT jlong JNICALL JNI(create)(JNIEnv*, jclass) {
    return reinterpret_cast<jlong>(new Session());
}
extern "C" JNIEXPORT void JNICALL JNI(destroy)(JNIEnv*, jclass, jlong id) {
    delete reinterpret_cast<Session*>(id);
}
extern "C" JNIEXPORT void JNICALL JNI(load)(JNIEnv *env, jclass, jlong id, jbyteArray data) {
    Session &s=*reinterpret_cast<Session*>(id);
    int bytes=env->GetArrayLength(data);
    if(bytes<0 || bytes>2*Session::limit || bytes%2) return;
    s.quiet();
    s.length=bytes/2;
    env->GetByteArrayRegion(data,0,bytes,reinterpret_cast<jbyte*>(s.samples));
}
extern "C" JNIEXPORT jint JNICALL JNI(render)(JNIEnv *env, jclass, jlong id,
        jintArray events, jint count, jshortArray pcm, jbyteArray leds) {
    auto &session=*reinterpret_cast<Session*>(id);
    jint queue[128];
    if(count<0 || count>128)return 0;
    env->GetIntArrayRegion(events,0,count,queue);
    for(int i=0;i<count;++i) session.event(queue[i]);
    int16_t block[384];
    unsigned char frame[248];
    unsigned state=session.render(block,leds?frame:nullptr);
    env->SetShortArrayRegion(pcm,0,384,block);
    if(leds) {session.info(frame+165); env->SetByteArrayRegion(leds,0,env->GetArrayLength(leds)>=248?248:165,reinterpret_cast<jbyte*>(frame));}
    return state;
}
