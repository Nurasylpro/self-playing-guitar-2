#pragma once
// Include inside namespace guitar, after params/PARAM_COUNT/MAX_FRET are defined.
// Preferences is intentionally used directly: only the explicit b1_* destinations
// below are writable; production namespaces are always opened read-only.
namespace bench_storage_detail {
inline const char* lastError="none";

template<class Store>
bool copyNamespace(const char* sourceName,const char* destinationName,bool parameters,bool legacyLong){
 Store source,destination;
 bool haveSource=source.begin(sourceName,true);
 if(!destination.begin(destinationName,false)){
  if(haveSource)source.end();
  lastError="cannot open isolated settings destination";return false;
 }
 // A power loss can leave an incomplete previous import. Clearing only the
 // isolated destination makes retries exact, including genuinely absent keys.
 if(!destination.clear()){
  if(haveSource)source.end();
  destination.end();lastError="cannot clear isolated settings destination";return false;
 }
 bool copied=true;
 if(haveSource){
  int count=parameters?PARAM_COUNT:MAX_FRET;
  for(int index=0;index<count;++index){
   char fretKey[8];
   if(!parameters)snprintf(fretKey,sizeof(fretKey),"%d",index+1);
   const char* key=parameters?params[index].key:fretKey;
   if(!source.isKey(key))continue;
   if(legacyLong){
    int32_t value=source.getLong(key,INT32_MAX);
    if(destination.putLong(key,value)!=sizeof(int32_t)){copied=false;break;}
   }else{
    // Preserve NaN tombstones rather than deleting them: modern fret clears
    // must not cause an old step-based position to be resurrected later.
    float value=source.getFloat(key,NAN);
    if(destination.putFloat(key,value)!=sizeof(float)){copied=false;break;}
   }
  }
  source.end();
 }
 destination.end();
 if(!copied)lastError="isolated settings copy write failed";
 return copied;
}

template<class Store> bool importSettings(){
 lastError="none";
 Store metadata;
 if(metadata.begin("b1_meta",true)){
  bool imported=metadata.getFloat("imported",0)==1.0f;
  metadata.end();if(imported)return true;
 }
 if(!copyNamespace<Store>("guitar","b1_guitar",true,false)||
    !copyNamespace<Store>("fretmm","b1_fretmm",false,false)||
    !copyNamespace<Store>("fdepth","b1_fdepth",false,false)||
    !copyNamespace<Store>("trim","b1_trim",false,false)||
    !copyNamespace<Store>("frets","b1_frets",false,true))return false;
 if(!metadata.begin("b1_meta",false)){lastError="cannot open import completion marker";return false;}
 bool marked=metadata.putFloat("imported",1.0f)==sizeof(float);
 metadata.end();if(!marked)lastError="cannot save import completion marker";
 return marked;
}
} // namespace bench_storage_detail

inline bool benchImportSettings(){return bench_storage_detail::importSettings<Preferences>();}
inline const char* benchSettingsImportError(){return bench_storage_detail::lastError;}
