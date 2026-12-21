#pragma once
#include <string>
#include <iostream>
#include "Ticket.h"
#include "Technician.h"
#include "Location.h"
#include "Locations.h"
#include "ProblemConfig.h"
#include "ConfigList.h"
#include "LinkedQueue.h"
#include "LinkedPriorityQueue.h"
#include "NRQueue.h"
#include "BusyList.h"

// One cancellation record: minute CT cancels request RID
struct CancelRecord
{
    int ct;
    int rid;
};

class Simulation
{
public:
    Simulation();
    ~Simulation();

    bool loadInput(const std::string& fileName);   // false if the file cannot be opened
    void run(bool interactive);                   // the per-minute event loop
    bool writeOutput(const std::string& fileName); // false if the file cannot be written

private:
    // ---- event steps, in spec order at every minute ----
    void processCompletions(int now);   // step 1: finish services due at `now`, release technicians
    void processArrivals(int now);      // step 2: insert tickets with QT == now, in input order
    void processCancellations(int now); // step 3: cancellations with CT == now, in input order
    bool processScheduling(int now);    // step 4: UR, then SR, then NR; returns true if any assignment happened

    void handleCancellation(int rid, int now);
    void assignTicket(Ticket* t, Technician* tech, int now);

    // ---- interactive display ----
    void displayState(int now);
    void printWaitingInfo(Ticket* t, bool showPR);
    void printURWaiting();
    void printFIFOWaiting(LinkedQueue<Ticket*>& q);
    void printWorking();
    void printCompletedIDs();

    // ---- statistics and output ----
    void printStats(std::ostream& out);
    std::string locationOf(int lid) const;
    std::string categoryOf(int pc) const;
    void giveFree(Technician* tech);
    void cleanup();

    // ---- data structures (Phase 1.1 selections) ----
    Locations* locations;                      // array indexed by LID (the only array)
    ConfigList config;                         // problem code -> category + duration
    LinkedQueue<Ticket*> allRequests;          // input order, consumed by QT
    LinkedQueue<CancelRecord> allCancels;      // input order, consumed by CT
    LinkedPriorityQueue<Ticket*> waitingUR;    // PR desc, QT asc, RID asc
    LinkedQueue<Ticket*> waitingSR;            // FCFS
    NRQueue waitingNR;                         // FCFS + cancelByID
    LinkedPriorityQueue<Technician*> freeST;   // smallest TID first
    LinkedPriorityQueue<Technician*> freeGT;   // smallest TID first
    BusyList busy;                             // earliest FT first + removeByTicketID
    LinkedPriorityQueue<Ticket*> completed;    // FT asc, then RID asc
    LinkedQueue<Ticket*> cancelledList;        // accepted cancellations (for cleanup)
    LinkedQueue<Technician*> allTechnicians;   // master list, ID order (for cleanup + stats)

    // ---- counters ----
    int stCount, gtCount, techCount;
    int simTime;
    int nrIn, srIn, urIn;          // input requests by type
    int nrDone, srDone, urDone;    // completed by type
    int cancelCount;               // accepted cancellations
    long sumWT, sumRes;            // over completed tickets only
};
