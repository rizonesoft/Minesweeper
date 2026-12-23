# Files

Where your game is kept, what happens when it cannot be saved, and how to remove everything.

## Where your game is

Everything is in the folder `%LOCALAPPDATA%\Minesweeper`. Paste that into the address bar of File Explorer to open it.

- `game.bin` holds the game, the settings, the statistics and the place of the window.
- `game.bin.damaged` is a saved game that could not be read whole. If there is one already, the next is `game.bin.damaged.1`, and so on. The program never reads them again, so you can delete them.
- `game.bin.lock` is empty. It keeps two open windows from writing at the same time, and stays there between saves.
- A file that ends in `.part` is a save that is being written. One that is still there when the program is closed can be deleted.

The program saves after every move. A new save takes the place of the old one only when it is written whole.

## Removing the program

Close the program and delete the folder `%LOCALAPPDATA%\Minesweeper`. That removes the game, the settings and the statistics.

## What leaves your computer

Nothing leaves your computer. There is no account, no update check and no telemetry, and the program is built without any function of Windows for a network: the build refuses each function that is not on the list of its tier.

## What a notice means

### Game not saved

The last move could not be written. The reason stands below it.

- **Retry** Tries again.
- **Close** Asks once more and then ends the program.
- **Play on** Goes on with the game.

### Save unconfirmed

The move was written, but the program could not make sure of it by reading it back. It may be saved or not.

- **Retry** Tries again.
- **Close** Asks once more and then ends the program.
- **Play on** Goes on with the game.

### Close without retrying?

You chose Close, and your latest moves may not be saved.

- **Go back** Returns to the notice before.
- **Close anyway** Ends the program. Your latest moves may be lost.

### Cannot open this game

The saved game is there and cannot be read now. It stays as it is.

- **Retry** Reads it again.
- **Check again** Reads it again. It stands in place of Retry when the game is of a newer version.
- **Close** Ends the program.

### Damaged save

The saved game was not whole and was set aside. At the start of the program a fresh game begins. While you play, your game goes on and is saved anew.

- **Continue** Closes the notice.

## Why a save failed

Until a save succeeds, moves made after Play on are only in the open window, and the foot says "Not saved".

A notice says why in one line:

- "This save needs a newer version." An older copy of the program found a game of a newer one. Use the newer one.
- "Another copy is saving. Try again shortly." Two windows are open. Close one of them.
- "Free some memory and try again." Close other programs first.
- "Allow access to move the damaged file." The folder does not let the program rename the file. Check its permissions.
- "Check access to your saved game." Windows did not let the program read `game.bin`.
- "Check free space and write access to" the folder above: the disk is full, or the folder cannot be written.
