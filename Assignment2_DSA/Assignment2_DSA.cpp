//Test file
#include <iostream>
#include <string>
#include "ClubManager.h"
using namespace std;

//Function header(s)
void generatePrompt();
int takeInput();
bool takeNumber(int& number);
string takeName();
void showMatch(const matchResult& result);
void processRequest(int choice, clubManager& manager);
//request loop
int main()
{
    clubManager management;
    cout << "\n\t<<< WELCOME TO CHESS CLUB PORTAL >>>" << endl;
    cout << management.openClub("club_data.txt").message << endl;
    int userResponse = 9;//arbitrary response
    while (userResponse != 0 && userResponse != 11) {
        generatePrompt();
        userResponse = takeInput();
        processRequest(userResponse, management);
    }cout << "Thanks for visiting! <3" << endl;
    return 0;
}
void generatePrompt() {
    cout << "\tHow can we serve you now? Press:(1-11) " << endl;
    cout << "\\_______________________________________________________/\n";
    cout << "\t1. New Registeration" << endl;
    cout << "\t2. Find Player's Profile" << endl;
    cout << "\t3. Remove Player" << endl;
    cout << "\t4. Conduct Match" << endl;
    cout << "\t5. Display Recent Event" << endl;
    cout << "\t6. Display Alphabetical Roaster" << endl;
    cout << "\t7. Display LeaderBoard" << endl;
    cout << "\t8. Find K-Nearest matchmacking opponents" << endl;
    cout << "\n--- PART B: FRIEND LOOKUP & TOP-K LEADERBOARD ---" << endl;
    cout << "\t9. Find Player Profile (by Username - Hash Table O(1))" << endl;
    cout << "\t10. Display Top-K Leaderboard (Max-Heap)" << endl;
    cout << "\t11. Exit" << endl;
    cout << "\\______________________________________________________/\n";
}
int takeInput() {
    int response;

    cout << "\nYour choice: ";

    if (!(cin >> response)) {
        if (cin.eof())//input stream is closed, quit instead of looping forever
            return 0;
        cin.clear();
        cin.ignore(1000, '\n');
        return -1;
    }
    cin.ignore(1000, '\n');//throw away anything left on the line
    return response;
}
bool takeNumber(int& number) {
    if (!(cin >> number)) {
        cin.clear();
        cin.ignore(1000, '\n');
        return false;
    }
    cin.ignore(1000, '\n');
    return true;
}
string takeName() {
    string name;
    getline(cin, name);//whole line, so extra words never reach the menu as commands
    return name;
}
void showMatch(const matchResult& result) {
    cout << result.message << endl;
    if (!result.success())
        return;
    cout << result.game.title << " after " << (result.game.moves.size() + 1) / 2 << " moves (" << result.game.opening << ", "
        << result.game.control.getName() << " " << result.game.control.getCategory() << ")" << endl;
    cout << result.game.explanation << endl;
    cout << result.player1 << endl;
    cout << result.player2 << endl;
}
void processRequest(int choice, clubManager& manager) {
    string name;
    string other;
    int option = 0;
    int k = 0;
    switch (choice) {
    case 0:
        break;
    case 1:
        cout << "\nPlayer Username: ";
        name = takeName();
        cout << manager.registerPlayer(name, 0, 0, 0, 0).message << endl;
        break;
    case 2:
        cout << "\nPlayer Username: ";
        name = takeName();
        manager.revealPlayer(name);
        break;
    case 3:
        cout << "\nPlayer Username: ";
        name = takeName();
        cout << manager.removePlayer(name).message << endl;
        break;
    case 4:
        cout << "\nFirst Player Username: ";
        name = takeName();
        cout << "Second Player Username: ";
        other = takeName();
        showMatch(manager.conductMatch(name, other));
        break;
    case 5:
        cout << "\n1. Forward (Head -> Tail)\n2. Backward (Tail -> Head)\nYour choice: ";
        if (!takeNumber(option)) {
            cout << "Invalid Choice!Try Again..." << endl;
            break;
        }
        switch (option) {
        case 1:
            manager.revealNoticeBoard();
            break;
        case 2:
            manager.revealNoticeBoardBackward();
            break;
        default:
            cout << "Invalid Choice!Try Again..." << endl;
        }
        break;
    case 6:
        cout << "\n1. Full Roster (A -> Z)\n2. Range of Usernames\nYour choice: ";
        if (!takeNumber(option)) {
            cout << "Invalid Choice!Try Again..." << endl;
            break;
        }
        switch (option) {
        case 1:
            manager.revealDirectory();
            break;
        case 2:
            cout << "From: ";
            name = takeName();
            cout << "To: ";
            other = takeName();
            manager.revealDirectoryRange(name, other);
            break;
        default:
            cout << "Invalid Choice!Try Again..." << endl;
        }
        break;
    case 7:
        cout << "\n1. Ascending (Lowest First)\n2. Descending (Highest First)\n3. Highest Player\n4. Lowest Player\nYour choice: ";
        if (!takeNumber(option)) {
            cout << "Invalid Choice!Try Again..." << endl;
            break;
        }
        switch (option) {
        case 1:
            manager.revealLeaderBoard();
            break;
        case 2:
            manager.revealLeaderBoardDescending();
            break;
        case 3:
            manager.revealTopPlayer();
            break;
        case 4:
            manager.revealBottomPlayer();
            break;
        default:
            cout << "Invalid Choice!Try Again..." << endl;
        }
        break;
    case 8:
        cout << "\nPlayer Username: ";
        name = takeName();
        cout << "Number of opponents (k): ";
        if (!takeNumber(k)) {
            cout << "k must be a number!" << endl;
            break;
        }
        manager.revealNearbyPlayers(name, k);
        break;
    case 9:
        cout << "\nPlayer Username: ";
        name = takeName();
        manager.revealPlayerByHash(name);
        break;
    case 10:
        cout << "\nHow many top players (k): ";
        if (!takeNumber(k)) {
            cout << "k must be a number!" << endl;
            break;
        }
        manager.revealTopK(k);
        break;
    case 11:
        break;
    default:
        cout << "Invalid Choice!Try Again...\n";
    }
}
