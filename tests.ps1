param([string]$E = ".\compact256.exe")
$ok = 0; $fail = 0
function Perft($fen, $d) {
    $out = ("position fen $fen", "go perft $d", "quit") | & $E
    ($out | Select-String "Nodes searched").ToString().Split(" ")[2]
}
function Perft960($fen, $d) {
    $out = ("setoption name UCI_Chess960 value true", "position fen $fen", "go perft $d", "quit") | & $E
    ($out | Select-String "Nodes searched").ToString().Split(" ")[2]
}
function Best($fen, $d) {
    $out = ("position fen $fen", "go depth $d", "quit") | & $E
    ($out | Select-String "bestmove").ToString().Split(" ")[1]
}
function BookBest($mvlist) {
    $out = ("position startpos moves $mvlist", "go", "quit") | & $E
    ($out | Select-String "bestmove").ToString().Split(" ")[1]
}
function Chk($name, $exp, $got) {
    if ("$exp" -eq "$got") { Write-Output "OK   $name"; $script:ok++ }
    else { Write-Output "FAIL $name : expected $exp, got $got"; $script:fail++ }
}
$S = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
$K = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"
Chk "perft start 1" 20 (Perft $S 1)
Chk "perft start 2" 400 (Perft $S 2)
Chk "perft start 3" 8902 (Perft $S 3)
Chk "perft start 4" 197281 (Perft $S 4)
Chk "perft start 5" 4865609 (Perft $S 5)
Chk "perft kiwipete 1" 48 (Perft $K 1)
Chk "perft kiwipete 2" 2039 (Perft $K 2)
Chk "perft kiwipete 3" 97862 (Perft $K 3)
Chk "perft kiwipete 4" 4085603 (Perft $K 4)
Chk "perft pos3 5" 674624 (Perft "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1" 5)
Chk "perft pos4 4" 422333 (Perft "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1" 4)
Chk "perft pos5 4" 2103487 (Perft "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8" 4)
Chk "mate-in-1 a" "a1a8" (Best "6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1" 2)
Chk "mate-in-1 b" "g1g7" (Best "7k/8/5K2/8/8/8/8/6Q1 w - - 0 1" 2)
Chk "queen take" "e4d5" (Best "4k3/8/8/3q4/4P3/8/8/4K3 w - - 0 1" 3)
Chk "knight fork" "f3e5" (Best "4k3/8/8/4q3/8/5N2/8/4K3 w - - 0 1" 3)
$bookstats = ("book", "quit") | & $E
Chk "book lines valid" "True" ((($bookstats | Select-String "bad 0") -ne $null).ToString())
Chk "book contents" "True" ((($bookstats | Select-String "270 openings, 276 famous games, 308 own lines") -ne $null).ToString())
Chk "book corrections loaded" "True" ((($bookstats | Select-String "loaded 97") -ne $null).ToString())
$b1 = BookBest ""
Chk "book first move" "True" ((@("e2e4", "d2d4", "g1f3", "c2c4", "b1c3", "f2f4") -contains $b1).ToString())
Chk "book alien gambit" "g5f7" (BookBest "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6")
Chk "book martian gambit" "g5e6" (BookBest "e2e4 c7c6 d2d4 d7d5 b1d2 d5e4 d2e4 c8f5 e4g5 f5g6 g1f3 h7h6")
$ob = ("setoption name OwnBook value false", "position startpos", "go depth 3", "quit") | & $E
Chk "ownbook off searches" "True" ((($ob | Select-String "info depth 3") -ne $null).ToString())
$sp = (("selfplay 10 5", "quit") | & $E | Select-Object -Last 1)
Chk "self-play 10 games" "selfplay OK:" ($sp.Substring(0, 12))
Chk "chess960 perft 3" 1289 (Perft960 "k7/8/8/8/8/8/8/RK5R w AH - 0 1" 3)
Write-Output ("size: {0} bytes" -f (Get-Item $E).Length)
Write-Output "RESULT: OK=$ok FAIL=$fail"
