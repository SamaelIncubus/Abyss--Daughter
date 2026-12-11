// Gives access to the Game class declaration.
#include "Game.hpp"
// Allows us to handle standard C++ exceptions
#include <exception>
// Allows us to print messages to the console
#include <iostream>

/** 
 * The main function is only responsible for creating the Game object,
 * starting the application and handling standard exceptions
 */
int main()
{
    try
    {
		// Create a Game object and run the game
        // Automatic local object: its members are destroyed when main leaves this scope.
        Game game;
        // Propagate the application exit status returned by Game::run().
        return game.run();
    }
    // Catch standard exceptions that escape Game construction or execution.
    catch (const std::exception &e)
    {
        // Returning 1: failure, 0: indicates successful termination.
        // Write the exception message to the standard error stream.
        std::cerr << "Game error: " << e.what() << '\n';
        return 1;
    }
}
