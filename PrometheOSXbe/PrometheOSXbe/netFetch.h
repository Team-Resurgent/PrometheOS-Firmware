#pragma once
#include "xboxinternals.h"

// Minimal plain HTTP/1.0 client and DNS lookup
class netFetch {
  public:
    static bool resolve(const char* host, uint32_t& addr);
    // GET into buf, body/bodyLen locate the body. false unless the status is 200
    static bool httpGet(const char* host, const char* path, char* buf, uint32_t cap, uint32_t* body, uint32_t* bodyLen,
        volatile bool* cancel = NULL);
    static bool networkUsable(); // link up and network ready
    static const char* whyNot() { return sWhyNot; } // why networkUsable failed

  private:
    static const char* sWhyNot;
};
