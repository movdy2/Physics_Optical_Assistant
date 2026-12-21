#include "Simulation.h"
#include <fstream>
#include <iomanip>

using namespace std;

Simulation::Simulation()
    : locations(nullptr),
      waitingUR(urOrder),
      freeST(freeTechOrder),
      freeGT(freeTechOrder),
      completed(completedOrder),
      stCount(0), gtCount(0), techCount(0),
      simTime(1),
      nrIn(0), srIn(0), urIn(0),
      nrDone(0), srDone(0), urDone(0),
      cancelCount(0),
      sumWT(0), sumRes(0)
{
}

Simulation::~Simulation()
{
    cleanup();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
bool Simulation::loadInput(const string& fileName)
{
    ifstream in(fileName.c_str());
    if (!in)
        return false;

    // L locations
    int L = 0;
    in >> L;
    locations = new Locations(L);
    for (int i = 1; i <= L; i++)
    {
        string code;
        in >> code;
        locations->add(new Location(i, code));
    }

    // K problem configurations: row i has code i
    int K = 0;
    in >> K;
    for (int i = 1; i <= K; i++)
    {
        char cat = 'B';
        int dur = 0;
        in >> cat >> dur;
        config.enqueue(new ProblemConfig(i, cat, dur));
    }

    // technicians: ST first (IDs 1..ST), then GT
    in >> stCount >> gtCount;
    techCount = stCount + gtCount;
    for (int id = 1; id <= stCount; id++)
    {
        Technician* tech = new Technician(id, "ST");
        allTechnicians.enqueue(tech);
        freeST.enqueue(tech);
    }
    for (int id = stCount + 1; id <= stCount + gtCount; id++)
    {
        Technician* tech = new Technician(id, "GT");
        allTechnicians.enqueue(tech);
        freeGT.enqueue(tech);
    }

    // R request records, sorted by QT (file order kept for equal QT)
    int R = 0;
    in >> R;
    for (int i = 0; i < R; i++)
    {
        string type;
        int qt = 0, rid = 0, lid = 0, pc = 0, pr = 0;
        in >> type >> qt >> rid >> lid >> pc;
        if (type == "UR")
        {
            in >> pr;
            urIn++;
        }
        else if (type == "SR")
            srIn++;
        else
            nrIn++;
        allRequests.enqueue(new Ticket(rid, qt, lid, type, pc, pr));
    }

    // C cancellation records, sorted by CT
    int C = 0;
    in >> C;
    for (int i = 0; i < C; i++)
    {
        CancelRecord cr;
        in >> cr.ct >> cr.rid;
        allCancels.enqueue(cr);
    }

    return true;
}

// ---------------------------------------------------------------------------
// Per-minute event loop
// ---------------------------------------------------------------------------
void Simulation::run(bool interactive)
{
    if (!interactive)
        cout << "Silent Mode, Simulation Starts..." << endl;

    int now = 1;
    for (;;)
    {
        // 1. complete services due at this minute, release technicians
        processCompletions(now);
        // 2. insert tickets whose QT is this minute, in input order
        processArrivals(now);
        // 3. process cancellations whose CT is this minute, in input order
        processCancellations(now);
        // 4. centralized assignment: UR first, then SR, then NR
        bool assigned = processScheduling(now);
        // 5. interactive display, then advance
        if (interactive)
            displayState(now);

        bool consumed = allRequests.isEmpty() && allCancels.isEmpty();
        bool waitingEmpty = waitingUR.isEmpty() && waitingSR.isEmpty() && waitingNR.isEmpty();

        // Termination: all records consumed, no waiting tickets, all technicians free
        if (consumed && waitingEmpty && busy.isEmpty())
        {
            simTime = now;
            break;
        }

        // Safety net: records consumed but the remaining waiting tickets can never
        // be served with the available technicians (e.g. no GT for an NR).
        if (consumed && busy.isEmpty() && !assigned && !waitingEmpty)
        {
            cerr << "Warning: simulation stalled at minute " << now
                 << "; waiting tickets cannot be served with the available technicians." << endl;
            simTime = now;
            break;
        }

        if (interactive)
        {
            cout << "Press Enter to advance to the next minute." << endl;
            string line;
            getline(cin, line);   // EOF simply advances, so tests never hang
        }
        now++;
    }
}

// Step 1: services finishing at `now`
void Simulation::processCompletions(int now)
{
    Technician* tech = nullptr;
    // BusyList is ordered by earliest FT, so every due completion is at the head
    while (busy.peek(tech) && tech->getCurrentTicket()->getFT() == now)
    {
        busy.dequeue(tech);
        Ticket* t = tech->getCurrentTicket();

        t->setStatus(TicketStatus::Completed);
        if (t->getType() == "NR")      nrDone++;
        else if (t->getType() == "SR") srDone++;
        else                           urDone++;
        sumWT += t->getWaitingTime();
        sumRes += t->getResolutionTime();

        tech->releaseTicket();         // busy time += FT - ST
        completed.enqueue(t);
        giveFree(tech);
    }
}

// Step 2: arrivals at `now`
void Simulation::processArrivals(int now)
{
    Ticket* t = nullptr;
    while (allRequests.peek(t) && t->getQT() == now)
    {
        allRequests.dequeue(t);
        if (t->getType() == "UR")      waitingUR.enqueue(t);
        else if (t->getType() == "SR") waitingSR.enqueue(t);
        else                           waitingNR.enqueue(t);
    }
}

// Step 3: cancellations at `now`
void Simulation::processCancellations(int now)
{
    CancelRecord cr;
    while (allCancels.peek(cr) && cr.ct == now)
    {
        allCancels.dequeue(cr);
        handleCancellation(cr.rid, now);
    }
}

void Simulation::handleCancellation(int rid, int now)
{
    // Only NR tickets may be cancelled.
    Ticket* t = waitingNR.cancelByID(rid);
    if (t != nullptr)                       // waiting NR: remove, keep order of the rest
    {
        t->setStatus(TicketStatus::Cancelled);
        cancelledList.enqueue(t);
        cancelCount++;
        return;
    }

    Technician* tech = busy.removeByTicketID(rid);
    if (tech != nullptr)                    // assigned NR: release the technician now
    {
        Ticket* cur = tech->getCurrentTicket();
        if (cur->getType() == "NR")
        {
            cur->setStatus(TicketStatus::Cancelled);
            tech->releaseTicket(now);       // busy time = now - ST, then free
            giveFree(tech);
            cancelledList.enqueue(cur);
            cancelCount++;
        }
        else                                // SR/UR in service: not cancellable, put back
        {
            busy.enqueue(tech);
        }
        return;
    }
    // Otherwise ignore: unknown ID, unreleased request, SR/UR waiting,
    // completed ticket, or a ticket already cancelled.
}

// Step 4: centralized scheduling
bool Simulation::processScheduling(int now)
{
    bool assignedAny = false;
    Ticket* t = nullptr;
    Technician* tech = nullptr;

    // 1-2. UR first (PR desc, QT asc, RID asc): smallest free GT, else smallest free ST
    while (waitingUR.peek(t))
    {
        if (!freeGT.dequeue(tech) && !freeST.dequeue(tech))
            break;                          // no eligible technician available
        waitingUR.dequeue(t);
        assignTicket(t, tech, now);
        assignedAny = true;
    }

    // 3. SR next, FCFS, ST only
    while (waitingSR.peek(t))
    {
        if (!freeST.dequeue(tech))
            break;
        waitingSR.dequeue(t);
        assignTicket(t, tech, now);
        assignedAny = true;
    }

    // 4. NR last, FCFS, GT only
    while (waitingNR.peek(t))
    {
        if (!freeGT.dequeue(tech))
            break;
        waitingNR.dequeue(t);
        assignTicket(t, tech, now);
        assignedAny = true;
    }

    return assignedAny;
}

void Simulation::assignTicket(Ticket* t, Technician* tech, int now)
{
    ProblemConfig* cfg = config.findByCode(t->getPC());
    int duration = (cfg != nullptr) ? cfg->getDuration() : 0;

    t->setAT(now);                  // AT = ST
    t->setST(now);
    t->setFT(now + duration);       // FT = ST + S
    t->setTID(tech->getTID());
    t->setStatus(TicketStatus::InService);
    tech->assignTicket(t);
    busy.enqueue(tech);
}

void Simulation::giveFree(Technician* tech)
{
    if (tech->getType() == "ST")
        freeST.enqueue(tech);
    else
        freeGT.enqueue(tech);
}

// ---------------------------------------------------------------------------
// Interactive display
// ---------------------------------------------------------------------------
string Simulation::locationOf(int lid) const
{
    Location* loc = (locations != nullptr) ? locations->getByLID(lid) : nullptr;
    return (loc != nullptr) ? loc->getCode() : "?";
}

string Simulation::categoryOf(int pc) const
{
    ProblemConfig* cfg = const_cast<ConfigList&>(config).findByCode(pc);
    if (cfg == nullptr)
        return "?";
    string s(1, cfg->getCategory());
    return s;
}

void Simulation::printWaitingInfo(Ticket* t, bool showPR)
{
    cout << t->getRID() << " (" << t->getType()
         << ", " << locationOf(t->getLID())
         << ", " << categoryOf(t->getPC());
    if (showPR)
        cout << ", PR " << t->getPR();
    cout << ")";
}

void Simulation::printURWaiting()
{
    if (waitingUR.isEmpty())
    {
        cout << "none";
        return;
    }
    LinkedPriorityQueue<Ticket*> tmp(urOrder);
    Ticket* t = nullptr;
    bool first = true;
    while (waitingUR.dequeue(t))
    {
        if (!first) cout << ", ";
        printWaitingInfo(t, true);
        first = false;
        tmp.enqueue(t);
    }
    while (tmp.dequeue(t))
        waitingUR.enqueue(t);
}

void Simulation::printFIFOWaiting(LinkedQueue<Ticket*>& q)
{
    if (q.isEmpty())
    {
        cout << "none";
        return;
    }
    LinkedQueue<Ticket*> tmp;
    Ticket* t = nullptr;
    bool first = true;
    while (q.dequeue(t))
    {
        if (!first) cout << ", ";
        printWaitingInfo(t, false);
        first = false;
        tmp.enqueue(t);
    }
    while (tmp.dequeue(t))
        q.enqueue(t);
}

void Simulation::printWorking()
{
    if (busy.isEmpty())
    {
        cout << "none";
        return;
    }
    BusyList tmp;
    Technician* tech = nullptr;
    bool first = true;
    while (busy.dequeue(tech))
    {
        if (!first) cout << ", ";
        Ticket* t = tech->getCurrentTicket();
        cout << "T" << tech->getTID() << " serving RID " << t->getRID()
             << " (" << t->getType()
             << ", " << locationOf(t->getLID())
             << ", " << categoryOf(t->getPC()) << ")";
        first = false;
        tmp.enqueue(tech);
    }
    while (tmp.dequeue(tech))
        busy.enqueue(tech);
}

void Simulation::printCompletedIDs()
{
    if (completed.isEmpty())
    {
        cout << "none";
        return;
    }
    LinkedPriorityQueue<Ticket*> tmp(completedOrder);
    Ticket* t = nullptr;
    bool first = true;
    while (completed.dequeue(t))
    {
        if (!first) cout << ", ";
        cout << t->getRID();
        first = false;
        tmp.enqueue(t);
    }
    while (tmp.dequeue(t))
        completed.enqueue(t);
}

void Simulation::displayState(int now)
{
    cout << "----- Minute " << now << " -----" << endl;
    cout << "Waiting UR : ";
    printURWaiting();
    cout << endl;
    cout << "Waiting SR : ";
    printFIFOWaiting(waitingSR);
    cout << endl;
    cout << "Waiting NR : ";
    printFIFOWaiting(waitingNR);
    cout << endl;
    cout << "Available  : ST " << freeST.getCount() << ", GT " << freeGT.getCount() << endl;
    cout << "Working    : ";
    printWorking();
    cout << endl;
    cout << "Completed  : ";
    printCompletedIDs();
    cout << endl;
    cout << "--------------------" << endl;
}

// ---------------------------------------------------------------------------
// Output file
// ---------------------------------------------------------------------------
bool Simulation::writeOutput(const string& fileName)
{
    ofstream out(fileName.c_str());
    if (!out)
        return false;

    // Table: FT RID QT WT ST AT TID LID, sorted by FT then RID
    // (completed queue already holds that order)
    // Column spacing reproduces the sample output in the project spec.
    out << "FT RID QT WT ST AT TID LID" << endl;
    LinkedPriorityQueue<Ticket*> tmp(completedOrder);
    Ticket* t = nullptr;
    while (completed.dequeue(t))
    {
        out << t->getFT() << "   "
            << t->getRID() << "   "
            << t->getQT() << "  "
            << t->getWaitingTime() << "  "
            << t->getST() << "  "
            << t->getAT() << "  "
            << t->getTID() << "   "
            << t->getLID() << endl;
        tmp.enqueue(t);
    }
    while (tmp.dequeue(t))
        completed.enqueue(t);

    out << endl;
    printStats(out);
    out.close();
    return true;
}

void Simulation::printStats(ostream& out)
{
    int completedTotal = nrDone + srDone + urDone;

    out << "Requests: " << (nrIn + srIn + urIn)
        << " [NR: " << nrIn << ", SR: " << srIn << ", UR: " << urIn << "]" << endl;
    out << "Completed: " << completedTotal
        << " [NR: " << nrDone << ", SR: " << srDone << ", UR: " << urDone << "]" << endl;
    out << "Cancelled: " << cancelCount << endl;
    out << "Locations: " << ((locations != nullptr) ? locations->getCount() : 0) << endl;
    out << "Technicians: " << techCount
        << " [Specialist: " << stCount << ", General: " << gtCount << "]" << endl;

    double avgWT = (completedTotal > 0) ? (double)sumWT / completedTotal : 0.0;
    double avgRes = (completedTotal > 0) ? (double)sumRes / completedTotal : 0.0;

    // Individual busy times, drained in technician-ID order
    long totalBusy = 0;
    string individuals;
    LinkedQueue<Technician*> tmp;
    Technician* tech = nullptr;
    bool first = true;
    while (allTechnicians.dequeue(tech))
    {
        totalBusy += tech->getBusyTime();
        if (!first)
            individuals += "; ";
        individuals += "technician " + to_string(tech->getTID())
                     + " = " + to_string(tech->getBusyTime());
        first = false;
        tmp.enqueue(tech);
    }
    while (tmp.dequeue(tech))
        allTechnicians.enqueue(tech);

    double avgBusy = (techCount > 0) ? (double)totalBusy / techCount : 0.0;
    double util = (techCount > 0)
                ? 100.0 * totalBusy / ((double)techCount * simTime)
                : 0.0;

    out << fixed << setprecision(2);
    out << "Average waiting time: " << avgWT << endl;
    out << "Average resolution time: " << avgRes << endl;
    out << "Average busy time: " << avgBusy << endl;
    out << "Simulation time: " << simTime << endl;
    out << "Average utilisation: " << util << "%" << endl;
    out << endl;
    if (techCount == 0)
        out << "Individual busy times: none. Total = 0 minutes." << endl;
    else
        out << "Individual busy times: " << individuals
            << ". Total = " << totalBusy << " minutes." << endl;

    return;
}

// ---------------------------------------------------------------------------
// Cleanup: every structure owns only its nodes; objects are owned here
// ---------------------------------------------------------------------------
void Simulation::cleanup()
{
    Ticket* t = nullptr;
    while (allRequests.dequeue(t))  delete t;
    while (waitingUR.dequeue(t))    delete t;
    while (waitingSR.dequeue(t))    delete t;
    while (waitingNR.dequeue(t))    delete t;
    while (completed.dequeue(t))    delete t;
    while (cancelledList.dequeue(t)) delete t;

    // technicians are deleted through the master list only
    Technician* tech = nullptr;
    while (freeST.dequeue(tech)) ;
    while (freeGT.dequeue(tech)) ;
    while (busy.dequeue(tech)) ;
    while (allTechnicians.dequeue(tech)) delete tech;

    ProblemConfig* pc = nullptr;
    while (config.dequeue(pc)) delete pc;

    delete locations;
    locations = nullptr;
}
