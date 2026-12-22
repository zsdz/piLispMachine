;; ============================================
;; Tic-Tac-Toe - microlisp edition
;; AI: rule priority (win / block / center / corner / random)
;; ============================================

(define (nth lst n)
  (if (= n 0)
      (car lst)
      (nth (cdr lst) (- n 1))))

(define (set-nth lst n val)
  (if (= n 0)
      (cons val (cdr lst))
      (cons (car lst) (set-nth (cdr lst) (- n 1) val))))

(define (make-board)
  '(0 0 0 0 0 0 0 0 0))

(define (empty-cells-helper board i acc)
  (cond ((= i 9) acc)
        ((= (nth board i) 0) (empty-cells-helper board (+ i 1) (cons i acc)))
        (#t (empty-cells-helper board (+ i 1) acc))))

(define (empty-cells board)
  (empty-cells-helper board 0 '()))

(define (full? board)
  (null? (empty-cells board)))

(define winning-lines
  '((0 1 2) (3 4 5) (6 7 8)
    (0 3 6) (1 4 7) (2 5 8)
    (0 4 8) (2 4 6)))

(define (line-winner? board line player)
  (cond ((= (nth board (car line)) player)
         (cond ((= (nth board (cadr line)) player)
                (= (nth board (caddr line)) player))
               (#t #f)))
        (#t #f)))

(define (winner-helper board player lines)
  (cond ((null? lines) #f)
        ((line-winner? board (car lines) player) #t)
        (#t (winner-helper board player (cdr lines)))))

(define (winner? board player)
  (winner-helper board player winning-lines))

;; ---------- AI: rule priority ----------

(define (member? x lst)
  (cond ((null? lst) #f)
        ((= x (car lst)) #t)
        (#t (member? x (cdr lst)))))

(define (would-win? board pos player)
  (winner? (set-nth board pos player) player))

;; Find a position where player can win immediately, or -1
(define (find-winning-move board player moves)
  (cond ((null? moves) -1)
        ((would-win? board (car moves) player) (car moves))
        (#t (find-winning-move board player (cdr moves)))))

;; Find the first available corner
(define (first-corner moves)
  (cond ((null? moves) -1)
        ((member? (car moves) '(0 2 6 8)) (car moves))
        (#t (first-corner (cdr moves)))))

;; Pick a position: center > corner > any
(define (pick-strategic moves)
  (cond ((null? moves) -1)
        ((member? 4 moves) 4)
        (#t
         (let ((corner (first-corner moves)))
           (cond ((!= corner -1) corner)
                 (#t (car moves)))))))

(define (computer-move board)
  (let ((moves (empty-cells board)))
    (let ((win (find-winning-move board 2 moves)))
      (cond ((!= win -1) win)
            (#t
             (let ((block (find-winning-move board 1 moves)))
               (cond ((!= block -1) block)
                     (#t (pick-strategic moves)))))))))

;; ---------- Output ----------

(define (print-cell v)
  (cond ((= v 0) (print2 "."))
        ((= v 1) (print2 "X"))
        ((= v 2) (print2 "O"))
        (#t      (print2 "?"))))

(define (print-board board)
  (print "  0 1 2")
  (print2 "0 ")
  (print-cell (nth board 0)) (print2 " ")
  (print-cell (nth board 1)) (print2 " ")
  (print-cell (nth board 2)) (print "")
  (print2 "1 ")
  (print-cell (nth board 3)) (print2 " ")
  (print-cell (nth board 4)) (print2 " ")
  (print-cell (nth board 5)) (print "")
  (print2 "2 ")
  (print-cell (nth board 6)) (print2 " ")
  (print-cell (nth board 7)) (print2 " ")
  (print-cell (nth board 8)) (print "")
  (print ""))

;; ---------- Round ----------

(define (play-round board human-pos)
  (let ((b1 (set-nth board human-pos 1)))
    (cond ((winner? b1 1) (cons 1 b1))
          ((full? b1)     (cons 0 b1))
          (#t
           (let ((cpos (computer-move b1)))
             (let ((b2 (set-nth b1 cpos 2)))
               (cond ((winner? b2 2) (cons 2 b2))
                     ((full? b2)     (cons 0 b2))
                     (#t             (cons 3 b2)))))))))

;; ---------- Interactive loop ----------

(define (game-loop board)
  (print-board board)
  (print2 "Enter move (0-8): ")
  (let ((pos (read)))
    (let ((r (play-round board pos)))
      (cond ((= (car r) 1) (print-board (cdr r)) (print "You win!"))
            ((= (car r) 2) (print-board (cdr r)) (print "Computer wins!"))
            ((= (car r) 0) (print-board (cdr r)) (print "Draw!"))
            (#t (game-loop (cdr r)))))))

(define (start)
  (print "=== Tic-Tac-Toe ===")
  (print "You are X, computer is O")
  (game-loop (make-board)))