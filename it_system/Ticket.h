#pragma once
#include <string>
#include <iostream>
using namespace std;

// Lifecycle of a ticket during the simulation
enum class TicketStatus { Waiting, InService, Completed, Cancelled };

class Ticket
{
private:
    int rid;        // unique request ID
    int qt;         // request time (queue time)
    int lid;        // university location ID
    string type;    // NR, SR or UR
    int pc;         // problem code
    int pr;         // priority (UR only)
    int at;         // assignment time
    int st;         // service start time
    int ft;         // service finish time
    int tid;        // assigned technician ID (-1 until assigned)
    TicketStatus status;

public:
    Ticket(int r = 0, int q = 0, int l = 0, string t = "NR", int p = 0, int prio = 0);

    int getRID() const { return rid; }
    int getQT() const { return qt; }
    int getLID() const { return lid; }
    string getType() const { return type; }
    int getPC() const { return pc; }
    int getPR() const { return pr; }
    int getAT() const { return at; }
    int getST() const { return st; }
    int getFT() const { return ft; }
    int getTID() const { return tid; }
    TicketStatus getStatus() const { return status; }

    void setAT(int value) { at = value; }
    void setST(int value) { st = value; }
    void setFT(int value) { ft = value; }
    void setTID(int value) { tid = value; }
    void setStatus(TicketStatus value) { status = value; }

    int getWaitingTime() const;      // WT  = ST - QT
    int getResolutionTime() const;   // FT - QT
};

// prints the RID (used by queue print() methods)
ostream& operator<<(ostream& out, const Ticket& t);
ostream& operator<<(ostream& out, const Ticket* t);
