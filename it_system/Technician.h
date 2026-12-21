#pragma once
#include <iostream>
#include <string>
#include "Ticket.h"
using namespace std;

class Technician
{
private:
    int tid;               // technician ID: ST first, then GT, increasing
    string type;           // "ST" or "GT"
    int busyTime;          // cumulative minutes spent serving tickets
    Ticket* currentTicket; // ticket being served, nullptr when free

public:
    Technician(int id = 0, string t = "ST");

    int getTID() const { return tid; }
    string getType() const { return type; }
    int getBusyTime() const { return busyTime; }
    Ticket* getCurrentTicket() const { return currentTicket; }

    bool isBusy() const;
    void assignTicket(Ticket* t);
    void releaseTicket();        // normal completion: busy time += FT - ST
    void releaseTicket(int until); // released at minute `until` (cancellation): busy time += until - ST
};

// prints the TID
ostream& operator<<(ostream& out, const Technician& t);
ostream& operator<<(ostream& out, const Technician* t);
