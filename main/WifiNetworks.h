#pragma once

// The Wi-Fi networks the watch may join for its internet updates (Internet), set in the setup
// portal and kept in NVS. The portal's page never gets a password back, only that there is one.
struct WifiNetworks
{
    static const int MaxNetworks = 5;
    static const int NameSize = 33;      // 32 bytes and the final 0
    static const int PasswordSize = 65;  // 8 to 63 characters or 64 hex digits; empty: an open network

    struct Network
    {
        char name[NameSize];
        char password[PasswordSize];
    };

    int count;
    Network networks[MaxNetworks];

    // The network's place in the list, -1 when it is not there. Capitals do not matter: a name typed
    // by hand often has them wrong, and the join takes the name as the network sends it.
    int find( const char *name ) const;

    // Adds a network; false (and no change) when it cannot be one, is there already, or the list
    // is full.
    bool add( const char *name, const char *password );

    void load();
    void save() const;
};
