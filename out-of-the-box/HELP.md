# basic function

piLispMachine can use as an `lisp repl`

# filesystem function

(ls)
(cd "folderName")
(mkdir "folderName")
(unlink "fileOrFolderName")

(ls) can only display files in current folder."folderName" should write in double quotation marks,which microlisp needed

# qbasic style editor

Use (edit "fileName") to create&edit or open&edit a file.Ctrl+s to save,Ctrl+q to quit.(There is no prompt now)

# games now

Use (go) to play gnugo1.2.(print exit to exit the program).It's not very good at go, but it can be used

Use (ttt) to play TicTacToe