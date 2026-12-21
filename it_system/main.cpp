#include <iostream>
#include <string>
#include "Simulation.h"
#include "UnitTests.h"

using namespace std;

// Usage:
//   ./it_support                 -> prompt for mode and input file
//   ./it_support input.txt       -> prompt for mode only
//   ./it_support -s input.txt    -> silent mode, no prompts
//   ./it_support -i input.txt    -> interactive mode, no prompts
//   ./it_support -s in.txt out.txt
//   ./it_support -t              -> run Phase 1.2 unit tests
int main(int argc, char* argv[])
{
    bool modeChosen = false;
    bool interactive = false;
    bool inputChosen = false;
    bool testsOnly = false;
    string inputFileName;
    string outputFileName = "output.txt";

    for (int i = 1; i < argc; i++)
    {
        string arg = argv[i];
        if (arg == "-t")
            testsOnly = true;
        else if (arg == "-i")
        {
            interactive = true;
            modeChosen = true;
        }
        else if (arg == "-s")
        {
            interactive = false;
            modeChosen = true;
        }
        else if (arg.size() > 0 && arg[0] == '-')
        {
            cerr << "Unknown option: " << arg << endl;
            cerr << "Usage: ./it_support [-t | [-s|-i] [input.txt [output.txt]]]" << endl;
            return 1;
        }
        else if (!inputChosen)
        {
            inputFileName = arg;
            inputChosen = true;
        }
        else
        {
            outputFileName = arg;
        }
    }

    if (testsOnly)
        return runUnitTests();

    // Ask the user to choose Interactive or Silent mode at startup
    if (!modeChosen)
    {
        cout << "Select mode:" << endl;
        cout << "1 - Interactive" << endl;
        cout << "2 - Silent" << endl;
        cout << "Choice: ";
        string line;
        getline(cin, line);
        if (line == "1" || line == "i" || line == "I" || line == "interactive" || line == "Interactive")
            interactive = true;
        else if (line == "2" || line == "s" || line == "S" || line == "silent" || line == "Silent")
            interactive = false;
        else
        {
            cerr << "Invalid mode choice." << endl;
            return 1;
        }
    }

    if (!inputChosen)
    {
        cout << "Enter input file name: ";
        getline(cin, inputFileName);
    }

    Simulation sim;
    if (!sim.loadInput(inputFileName))
    {
        cerr << "Error: cannot open input file '" << inputFileName << "'." << endl;
        return 1;
    }

    sim.run(interactive);

    if (!sim.writeOutput(outputFileName))
    {
        cerr << "Error: cannot write output file '" << outputFileName << "'." << endl;
        return 1;
    }

    cout << "Simulation ends, Output file created." << endl;
    return 0;
}
