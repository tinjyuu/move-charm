struct Preferences {
  NOOP(begin) NOOP(getBytes)
  int getBytesLength(const char*){return 0;}
  size_t putBytes(const char*,void*,size_t n){return n;}
};
