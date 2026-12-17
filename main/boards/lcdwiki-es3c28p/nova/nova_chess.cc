#include "nova_display_internal.h"
#include "chess_pieces.h"

#include <cstdlib>
#include <cstring>

// ─── Compact chess engine + LVGL board ─────────────────────────────────────
// Port of the ESP32-2432S028R chess sketch. It runs entirely on the Nova LVGL
// display; the original TFT_eSPI/XPT2046 drawing is replaced by a 64-square
// LVGL grid. Portrait only: landscape shows a clear "not supported" panel.

namespace {

enum : int8_t { CH_EMPTY = 0, CH_PAWN, CH_KNIGHT, CH_BISHOP, CH_ROOK, CH_QUEEN, CH_KING };
enum : int8_t { CH_WHITE = 1, CH_BLACK = -1 };

struct ChessMove {
    int8_t fr, fc, tr, tc;
    int8_t capturedPiece, capturedColor;
    bool promotion;
    bool enPassant;
    bool castling;
    int8_t rookFromCol, rookToCol;
};

struct ChessState {
    int8_t board[8][8];
    int8_t color[8][8];
    bool wK, wQ, bK, bQ;
    int8_t epRow, epCol;
    int8_t turn;
};

ChessState cs;
bool csInit = false;
ChessMove gPseudo[128];
ChessMove gHuman[128];
ChessMove gCheck[128];
ChessMove gBest[128];
bool gameOver = false;
int selR = -1, selC = -1;
ChessMove legalMoves[128];
int legalCount = 0;
char statusText[72] = "Your turn (White)";

NovaDisplay* chessUi = nullptr;
lv_obj_t* sqObj[8][8];
lv_obj_t* sqImg[8][8];
lv_obj_t* statusLbl = nullptr;
void SaveChess();
bool LoadChess();

bool InBounds(int r, int c) { return r >= 0 && r < 8 && c >= 0 && c < 8; }

int PieceValue(int p) {
    switch (p) {
        case CH_PAWN: return 100;
        case CH_KNIGHT: return 320;
        case CH_BISHOP: return 330;
        case CH_ROOK: return 500;
        case CH_QUEEN: return 900;
        case CH_KING: return 20000;
        default: return 0;
    }
}

const int8_t kPawnPst[8][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},
    {50, 50, 50, 50, 50, 50, 50, 50},
    {10, 10, 20, 30, 30, 20, 10, 10},
    {5, 5, 10, 25, 25, 10, 5, 5},
    {0, 0, 0, 20, 20, 0, 0, 0},
    {5, -5, -10, 0, 0, -10, -5, 5},
    {5, 10, 10, -20, -20, 10, 10, 5},
    {0, 0, 0, 0, 0, 0, 0, 0},
};
const int8_t kKnightPst[8][8] = {
    {-50, -40, -30, -30, -30, -30, -40, -50},
    {-40, -20, 0, 0, 0, 0, -20, -40},
    {-30, 0, 10, 15, 15, 10, 0, -30},
    {-30, 5, 15, 20, 20, 15, 5, -30},
    {-30, 0, 15, 20, 20, 15, 0, -30},
    {-30, 5, 10, 15, 15, 10, 5, -30},
    {-40, -20, 0, 5, 5, 0, -20, -40},
    {-50, -40, -30, -30, -30, -30, -40, -50},
};
const int8_t kBishopPst[8][8] = {
    {-20, -10, -10, -10, -10, -10, -10, -20},
    {-10, 0, 0, 0, 0, 0, 0, -10},
    {-10, 0, 5, 10, 10, 5, 0, -10},
    {-10, 5, 5, 10, 10, 5, 5, -10},
    {-10, 0, 10, 10, 10, 10, 0, -10},
    {-10, 10, 10, 10, 10, 10, 10, -10},
    {-10, 5, 0, 0, 0, 0, 5, -10},
    {-20, -10, -10, -10, -10, -10, -10, -20},
};

int Pst(int piece, int r, int c, int color) {
    int rr = (color == CH_WHITE) ? r : (7 - r);
    switch (piece) {
        case CH_PAWN: return kPawnPst[rr][c];
        case CH_KNIGHT: return kKnightPst[rr][c];
        case CH_BISHOP: return kBishopPst[rr][c];
        default: return 0;
    }
}

void ChessInitBoard(ChessState& s) {
    memset(&s, 0, sizeof(s));
    const int8_t back[8] = {CH_ROOK, CH_KNIGHT, CH_BISHOP, CH_QUEEN, CH_KING, CH_BISHOP, CH_KNIGHT, CH_ROOK};
    for (int c = 0; c < 8; ++c) {
        s.board[0][c] = back[c]; s.color[0][c] = CH_BLACK;
        s.board[1][c] = CH_PAWN; s.color[1][c] = CH_BLACK;
        s.board[6][c] = CH_PAWN; s.color[6][c] = CH_WHITE;
        s.board[7][c] = back[c]; s.color[7][c] = CH_WHITE;
    }
    s.wK = s.wQ = s.bK = s.bQ = true;
    s.epRow = s.epCol = -1;
    s.turn = CH_WHITE;
}

void AddMove(ChessMove* moves, int& n, int fr, int fc, int tr, int tc, const ChessState& s,
             bool ep = false, bool castle = false, int rookFrom = -1, int rookTo = -1) {
    if (n >= 127) return;
    ChessMove m{};
    m.fr = (int8_t)fr; m.fc = (int8_t)fc; m.tr = (int8_t)tr; m.tc = (int8_t)tc;
    m.capturedPiece = s.board[tr][tc];
    m.capturedColor = s.color[tr][tc];
    m.promotion = (s.board[fr][fc] == CH_PAWN && ((s.color[fr][fc] == CH_WHITE && tr == 0) ||
                                                   (s.color[fr][fc] == CH_BLACK && tr == 7)));
    m.enPassant = ep;
    m.castling = castle;
    m.rookFromCol = (int8_t)rookFrom;
    m.rookToCol = (int8_t)rookTo;
    moves[n++] = m;
}

bool SquareAttacked(const ChessState& s, int row, int col, int by) {
    int pawnDir = (by == CH_WHITE) ? 1 : -1;
    int pr = row + pawnDir;
    if (InBounds(pr, col - 1) && s.board[pr][col - 1] == CH_PAWN && s.color[pr][col - 1] == by) return true;
    if (InBounds(pr, col + 1) && s.board[pr][col + 1] == CH_PAWN && s.color[pr][col + 1] == by) return true;

    const int kd[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
    for (auto& k : kd) {
        int r = row + k[0], c = col + k[1];
        if (InBounds(r, c) && s.board[r][c] == CH_KNIGHT && s.color[r][c] == by) return true;
    }

    const int diag[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
    for (auto& d : diag) {
        int r = row + d[0], c = col + d[1];
        while (InBounds(r, c)) {
            if (s.board[r][c] != CH_EMPTY) {
                if (s.color[r][c] == by && (s.board[r][c] == CH_BISHOP || s.board[r][c] == CH_QUEEN)) return true;
                break;
            }
            r += d[0]; c += d[1];
        }
    }
    const int straight[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (auto& d : straight) {
        int r = row + d[0], c = col + d[1];
        while (InBounds(r, c)) {
            if (s.board[r][c] != CH_EMPTY) {
                if (s.color[r][c] == by && (s.board[r][c] == CH_ROOK || s.board[r][c] == CH_QUEEN)) return true;
                break;
            }
            r += d[0]; c += d[1];
        }
    }
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc) {
            if (!dr && !dc) continue;
            int r = row + dr, c = col + dc;
            if (InBounds(r, c) && s.board[r][c] == CH_KING && s.color[r][c] == by) return true;
        }
    return false;
}

bool InCheck(const ChessState& s, int player) {
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c)
            if (s.board[r][c] == CH_KING && s.color[r][c] == player)
                return SquareAttacked(s, r, c, -player);
    return false;
}

void GeneratePseudo(const ChessState& s, int player, ChessMove* moves, int& n) {
    n = 0;
    int dir = (player == CH_WHITE) ? -1 : 1;
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            if (s.board[r][c] == CH_EMPTY || s.color[r][c] != player) continue;
            int p = s.board[r][c];

            if (p == CH_PAWN) {
                int nr = r + dir;
                if (InBounds(nr, c) && s.board[nr][c] == CH_EMPTY) {
                    AddMove(moves, n, r, c, nr, c, s);
                    int start = (player == CH_WHITE) ? 6 : 1;
                    if (r == start && InBounds(nr + dir, c) && s.board[nr + dir][c] == CH_EMPTY)
                        AddMove(moves, n, r, c, nr + dir, c, s);
                }
                for (int dc = -1; dc <= 1; dc += 2) {
                    int nc = c + dc;
                    if (!InBounds(nr, nc)) continue;
                    if (s.board[nr][nc] != CH_EMPTY && s.color[nr][nc] != player)
                        AddMove(moves, n, r, c, nr, nc, s);
                    if (s.epRow == nr && s.epCol == nc)
                        AddMove(moves, n, r, c, nr, nc, s, true);
                }
            } else if (p == CH_KNIGHT) {
                const int kd[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
                for (auto& k : kd) {
                    int nr = r + k[0], nc = c + k[1];
                    if (!InBounds(nr, nc)) continue;
                    if (s.board[nr][nc] == CH_EMPTY || s.color[nr][nc] != player)
                        AddMove(moves, n, r, c, nr, nc, s);
                }
            }
            if (p == CH_BISHOP || p == CH_QUEEN) {
                const int diag[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
                for (auto& d : diag) {
                    int nr = r + d[0], nc = c + d[1];
                    while (InBounds(nr, nc)) {
                        if (s.board[nr][nc] != CH_EMPTY) {
                            if (s.color[nr][nc] != player) AddMove(moves, n, r, c, nr, nc, s);
                            break;
                        }
                        AddMove(moves, n, r, c, nr, nc, s);
                        nr += d[0]; nc += d[1];
                    }
                }
            }
            if (p == CH_ROOK || p == CH_QUEEN) {
                const int straight[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
                for (auto& d : straight) {
                    int nr = r + d[0], nc = c + d[1];
                    while (InBounds(nr, nc)) {
                        if (s.board[nr][nc] != CH_EMPTY) {
                            if (s.color[nr][nc] != player) AddMove(moves, n, r, c, nr, nc, s);
                            break;
                        }
                        AddMove(moves, n, r, c, nr, nc, s);
                        nr += d[0]; nc += d[1];
                    }
                }
            }
            if (p == CH_KING) {
                for (int dr = -1; dr <= 1; ++dr)
                    for (int dc = -1; dc <= 1; ++dc) {
                        if (!dr && !dc) continue;
                        int nr = r + dr, nc = c + dc;
                        if (!InBounds(nr, nc)) continue;
                        if (s.board[nr][nc] == CH_EMPTY || s.color[nr][nc] != player)
                            AddMove(moves, n, r, c, nr, nc, s);
                    }
                int back = (player == CH_WHITE) ? 7 : 0;
                if (r == back && c == 4 && !InCheck(s, player)) {
                    bool canK = (player == CH_WHITE) ? s.wK : s.bK;
                    bool canQ = (player == CH_WHITE) ? s.wQ : s.bQ;
                    if (canK && s.board[back][5] == CH_EMPTY && s.board[back][6] == CH_EMPTY &&
                        !SquareAttacked(s, back, 5, -player) && !SquareAttacked(s, back, 6, -player))
                        AddMove(moves, n, r, c, back, 6, s, false, true, 7, 5);
                    if (canQ && s.board[back][3] == CH_EMPTY && s.board[back][2] == CH_EMPTY &&
                        s.board[back][1] == CH_EMPTY && !SquareAttacked(s, back, 3, -player) &&
                        !SquareAttacked(s, back, 2, -player))
                        AddMove(moves, n, r, c, back, 2, s, false, true, 0, 3);
                }
            }
        }
    }
}

void ApplyMove(ChessState& s, const ChessMove& m) {
    int piece = s.board[m.fr][m.fc];
    int color = s.color[m.fr][m.fc];

    if (m.enPassant) {
        s.board[m.fr][m.tc] = CH_EMPTY;
        s.color[m.fr][m.tc] = 0;
    }
    s.epRow = s.epCol = -1;
    if (piece == CH_PAWN && abs(m.tr - m.fr) == 2) {
        s.epRow = (m.fr + m.tr) / 2;
        s.epCol = m.fc;
    }

    s.board[m.tr][m.tc] = piece;
    s.color[m.tr][m.tc] = color;
    s.board[m.fr][m.fc] = CH_EMPTY;
    s.color[m.fr][m.fc] = 0;
    if (m.promotion) s.board[m.tr][m.tc] = CH_QUEEN;

    if (m.castling) {
        s.board[m.fr][m.rookToCol] = CH_ROOK;
        s.color[m.fr][m.rookToCol] = color;
        s.board[m.fr][m.rookFromCol] = CH_EMPTY;
        s.color[m.fr][m.rookFromCol] = 0;
    }
    if (piece == CH_KING) {
        if (color == CH_WHITE) s.wK = s.wQ = false;
        else s.bK = s.bQ = false;
    }
    if (piece == CH_ROOK) {
        if (color == CH_WHITE) {
            if (m.fc == 7) s.wK = false;
            if (m.fc == 0) s.wQ = false;
        } else {
            if (m.fc == 7) s.bK = false;
            if (m.fc == 0) s.bQ = false;
        }
    }
    if (m.capturedPiece == CH_ROOK) {
        if (m.capturedColor == CH_WHITE) {
            if (m.tc == 7 && m.tr == 7) s.wK = false;
            if (m.tc == 0 && m.tr == 7) s.wQ = false;
        } else {
            if (m.tc == 7 && m.tr == 0) s.bK = false;
            if (m.tc == 0 && m.tr == 0) s.bQ = false;
        }
    }
    s.turn = (int8_t)-s.turn;
}

void GenerateLegal(const ChessState& s, int player, ChessMove* moves, int& n) {
    ChessMove* pseudo = gPseudo;
    int pn = 0;
    GeneratePseudo(s, player, pseudo, pn);
    n = 0;
    for (int i = 0; i < pn; ++i) {
        ChessState copy = s;
        ApplyMove(copy, pseudo[i]);
        if (!InCheck(copy, player)) moves[n++] = pseudo[i];
    }
}

bool Mate(const ChessState& s, int player) {
    ChessMove* m = gCheck; int n = 0;
    GenerateLegal(s, player, m, n);
    return n == 0 && InCheck(s, player);
}
bool Stale(const ChessState& s, int player) {
    ChessMove* m = gCheck; int n = 0;
    GenerateLegal(s, player, m, n);
    return n == 0 && !InCheck(s, player);
}

// AI is Black; positive score is good for Black (same as original sketch).
int Evaluate(const ChessState& s) {
    int score = 0;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c)
            if (s.board[r][c] != CH_EMPTY) {
                int v = PieceValue(s.board[r][c]) + Pst(s.board[r][c], r, c, s.color[r][c]);
                score += (s.color[r][c] == CH_BLACK) ? v : -v;
            }
    return score;
}

ChessMove mmBuf[4][128];

int Search(ChessState& s, int depth, int alpha, int beta, bool maximizing) {
    if (depth == 0) return Evaluate(s);
    int player = maximizing ? CH_BLACK : CH_WHITE;
    ChessMove* moves = mmBuf[depth & 3];
    int n = 0;
    GenerateLegal(s, player, moves, n);
    if (n == 0) {
        if (InCheck(s, player)) return maximizing ? -30000 - depth : 30000 + depth;
        return 0;
    }
    if (maximizing) {
        int best = -32767;
        for (int i = 0; i < n; ++i) {
            ChessState copy = s;
            ApplyMove(copy, moves[i]);
            int v = Search(copy, depth - 1, alpha, beta, false);
            if (v > best) best = v;
            if (v > alpha) alpha = v;
            if (beta <= alpha) break;
        }
        return best;
    }
    int best = 32767;
    for (int i = 0; i < n; ++i) {
        ChessState copy = s;
        ApplyMove(copy, moves[i]);
        int v = Search(copy, depth - 1, alpha, beta, true);
        if (v < best) best = v;
        if (v < beta) beta = v;
        if (beta <= alpha) break;
    }
    return best;
}

ChessMove BestBlackMove(const ChessState& root) {
    ChessMove* moves = gBest; int n = 0;
    GenerateLegal(root, CH_BLACK, moves, n);
    if (n == 0) return ChessMove{};
    ChessMove best = moves[0];
    int bestVal = -32767;
    for (int i = 0; i < n; ++i) {
        ChessState copy = root;
        ApplyMove(copy, moves[i]);
        int v = Search(copy, 1, -32767, 32767, false);
        if (v > bestVal) { bestVal = v; best = moves[i]; }
    }
    return best;
}

void SetStatus(const char* text) {
    strncpy(statusText, text, sizeof(statusText) - 1);
    statusText[sizeof(statusText) - 1] = '\0';
    if (statusLbl) lv_label_set_text(statusLbl, statusText);
}

const lv_image_dsc_t* PieceImage(int piece, int color) {
    static const lv_image_dsc_t* white[7] = {
        nullptr, &chess_img_wp, &chess_img_wn, &chess_img_wb,
        &chess_img_wr, &chess_img_wq, &chess_img_wk};
    static const lv_image_dsc_t* black[7] = {
        nullptr, &chess_img_bp, &chess_img_bn, &chess_img_bb,
        &chess_img_br, &chess_img_bq, &chess_img_bk};
    if (piece <= 0 || piece > 6) return nullptr;
    return (color == CH_WHITE) ? white[piece] : black[piece];
}

void RefreshBoard() {
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            lv_obj_t* obj = sqObj[r][c];
            lv_obj_t* img = sqImg[r][c];
            if (!obj || !img) continue;

            bool selected = (selR == r && selC == c);
            bool target = false;
            for (int i = 0; i < legalCount; ++i)
                if (legalMoves[i].tr == r && legalMoves[i].tc == c) { target = true; break; }

            uint32_t base = ((r + c) & 1) ? 0x8B6B43 : 0xE8D9B0;
            lv_obj_set_style_bg_color(obj, lv_color_hex(base), 0);
            lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(obj, selected || target ? 2 : 0, 0);
            if (selected) lv_obj_set_style_border_color(obj, C_CYAN, 0);
            else if (target) lv_obj_set_style_border_color(obj, C_AMBER, 0);

            int p = cs.board[r][c];
            if (p == CH_EMPTY) {
                lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
                lv_image_set_src(img, PieceImage(p, cs.color[r][c]));
            }
        }
    }
}

void NewGame();

void FinishCheckState(int sideToMove) {
    if (Mate(cs, sideToMove)) {
        gameOver = true;
        SetStatus(sideToMove == CH_WHITE ? "Checkmate! AI wins!" : "Checkmate! You win!");
    } else if (Stale(cs, sideToMove)) {
        gameOver = true;
        SetStatus("Stalemate!");
    } else if (InCheck(cs, sideToMove)) {
        SetStatus(sideToMove == CH_WHITE ? "You're in check!" : "AI in check!");
    } else {
        SetStatus(sideToMove == CH_WHITE ? "Your turn (White)" : "AI thinking...");
    }
}

void ApplyHumanMove(int idx) {
    if (gameOver || cs.turn != CH_WHITE) return;
    int r = idx / 8, c = idx % 8;

    if (!(selR == r && selC == c) && selR < 0) {
        if (cs.board[r][c] != CH_EMPTY && cs.color[r][c] == CH_WHITE) {
            selR = r; selC = c; legalCount = 0;
            ChessMove* all = gHuman; int n = 0;
            GenerateLegal(cs, CH_WHITE, all, n);
            for (int i = 0; i < n; ++i)
                if (all[i].fr == r && all[i].fc == c && legalCount < 128)
                    legalMoves[legalCount++] = all[i];
            SetStatus("Select destination");
            RefreshBoard();
        }
        return;
    }

    if (selR == r && selC == c) {
        selR = selC = -1; legalCount = 0;
        SetStatus("Your turn (White)");
        RefreshBoard();
        return;
    }

    if (cs.board[r][c] != CH_EMPTY && cs.color[r][c] == CH_WHITE) {
        selR = r; selC = c; legalCount = 0;
        ChessMove* all = gHuman; int n = 0;
        GenerateLegal(cs, CH_WHITE, all, n);
        for (int i = 0; i < n; ++i)
            if (all[i].fr == r && all[i].fc == c && legalCount < 128)
                legalMoves[legalCount++] = all[i];
        SetStatus("Select destination");
        RefreshBoard();
        return;
    }

    int chosen = -1;
    for (int i = 0; i < legalCount; ++i)
        if (legalMoves[i].tr == r && legalMoves[i].tc == c) { chosen = i; break; }
    if (chosen < 0) {
        SetStatus("Invalid move!");
        return;
    }

    ChessMove m = legalMoves[chosen];
    ApplyMove(cs, m);
    selR = selC = -1; legalCount = 0;
    RefreshBoard();
    FinishCheckState(CH_BLACK);
    if (gameOver) { SaveChess(); return; }

    SetStatus("AI thinking...");
    lv_refr_now(nullptr);
    ChessMove ai = BestBlackMove(cs);
    // If there are no legal replies, FinishCheckState already catches it.
    GenerateLegal(cs, CH_BLACK, legalMoves, legalCount);
    if (legalCount > 0) {
        ApplyMove(cs, ai);
        RefreshBoard();
        FinishCheckState(CH_WHITE);
    } else {
        FinishCheckState(CH_BLACK);
    }
    SaveChess();
}

void SaveChess() {
    char buf[96];
    int pos = 0;
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            int v = 0;
            if (cs.board[r][c] != CH_EMPTY) {
                v = cs.board[r][c] + (cs.color[r][c] == CH_BLACK ? 8 : 0);
            }
            buf[pos++] = (char)('0' + v);
        }
    }
    buf[pos++] = cs.wK ? '1' : '0';
    buf[pos++] = cs.wQ ? '1' : '0';
    buf[pos++] = cs.bK ? '1' : '0';
    buf[pos++] = cs.bQ ? '1' : '0';
    buf[pos++] = (char)('0' + (cs.epRow + 1));
    buf[pos++] = (char)('0' + (cs.epCol + 1));
    buf[pos++] = (cs.turn == CH_WHITE) ? '0' : '1';
    buf[pos++] = gameOver ? '1' : '0';
    buf[pos] = '\0';
    Settings s("chess", true);
    s.SetString("state", std::string(buf));
}

bool LoadChess() {
    Settings s("chess", false);
    std::string st = s.GetString("state", "");
    if (st.size() < 72) return false;
    ChessState tmp{};
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            int v = st[r * 8 + c] - '0';
            if (v < 0 || v > 14) return false;
            if (v == 0) {
                tmp.board[r][c] = CH_EMPTY;
                tmp.color[r][c] = 0;
            } else if (v < 8) {
                tmp.board[r][c] = (int8_t)v;
                tmp.color[r][c] = CH_WHITE;
            } else {
                tmp.board[r][c] = (int8_t)(v - 8);
                tmp.color[r][c] = CH_BLACK;
            }
        }
    }
    tmp.wK = st[64] == '1';
    tmp.wQ = st[65] == '1';
    tmp.bK = st[66] == '1';
    tmp.bQ = st[67] == '1';
    tmp.epRow = (int8_t)((st[68] - '0') - 1);
    tmp.epCol = (int8_t)((st[69] - '0') - 1);
    tmp.turn = (st[70] == '1') ? CH_BLACK : CH_WHITE;
    cs = tmp;
    gameOver = (st[71] == '1');
    selR = selC = -1;
    legalCount = 0;
    return true;
}

void NewGame() {
    ChessInitBoard(cs);
    gameOver = false;
    selR = selC = -1;
    legalCount = 0;
    SetStatus("Your turn (White)");
    RefreshBoard();
    SaveChess();
}

} // namespace

void NovaDisplay::BuildChess() {
    lv_obj_t* root = NewRoot();
    MakeHeader(root, "CHESS");

    // Portrait-only game. Landscape gets an explicit unsupported message.
    if (width_ > height_) {
        lv_obj_t* panel = MakePanel(root, (width_ - 260) / 2, (height_ - 140) / 2, 260, 140,
                                    C_PANEL, C_AMBER, 14);
        MakeLabel(panel, "CHESS HANYA PORTRAIT", 10, 14, 240, 22, FONT_14, C_AMBER,
                  LV_TEXT_ALIGN_CENTER);
        MakeLabel(panel, "Game ini tidak mendukung rotasi miring/landscape.\n"
                         "Putar layar kembali ke portrait untuk bermain.",
                  14, 44, 232, 46, FONT_12, C_TEXT, LV_TEXT_ALIGN_CENTER);
        MakeButton(panel, "ROTASI KE PORTRAIT", 40, 100, 180, 28, C_PANEL_2, C_AMBER, C_TEXT,
                   FONT_10, [](lv_event_t* e) {
                       (void)e;
                       Board::GetInstance().RotateDisplay();
                   }, nullptr);
        MakeBottomNav(root, PAGE_CHESS);
        return;
    }

    chessUi = this;
    bool resumed = false;
    if (!csInit) {
        if (LoadChess()) {
            csInit = true;
            resumed = true;
        } else {
            ChessInitBoard(cs);
            csInit = true;
        }
    }
    if (gameOver) {
        SetStatus("Game selesai - tekan NEW GAME");
    } else if (resumed) {
        SetStatus(cs.turn == CH_WHITE ? "Sesi terakhir - giliran Anda (White)" : "Sesi terakhir - giliran AI");
    }

    statusLbl = MakeLabel(root, statusText, 0, 38, width_, 16, FONT_10, C_TEXT,
                          LV_TEXT_ALIGN_CENTER);
    const int sq = 26;
    const int ox = (width_ - sq * 8) / 2;
    const int oy = 56;

    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            lv_obj_t* obj = lv_btn_create(root);
            lv_obj_set_pos(obj, ox + c * sq, oy + r * sq);
            lv_obj_set_size(obj, sq, sq);
            lv_obj_set_style_radius(obj, 0, 0);
            lv_obj_set_style_border_width(obj, 0, 0);
            lv_obj_set_style_pad_all(obj, 0, 0);
            lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_style_bg_color(obj, lv_color_hex(((r + c) & 1) ? 0x8B6B43 : 0xE8D9B0), 0);
            lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);

            lv_obj_t* img = lv_image_create(obj);
            lv_obj_center(img);

            sqObj[r][c] = obj;
            sqImg[r][c] = img;
            lv_obj_set_user_data(obj, (void*)(intptr_t)(r * 8 + c));
            lv_obj_add_event_cb(obj, [](lv_event_t* e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                auto* target = (lv_obj_t*)lv_event_get_target(e);
                int idx = (int)(intptr_t)lv_obj_get_user_data(target);
                ApplyHumanMove(idx);
            }, LV_EVENT_CLICKED, this);
        }
    }

    MakeButton(root, "NEW GAME", 16, 268, width_ - 32, 20, C_PANEL_2, C_MINT, C_TEXT, FONT_10,
               [](lv_event_t* e) {
                   if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                   NewGame();
               }, this);

    RefreshBoard();

    // If a saved session was interrupted on Black's turn, finish the AI move
    // immediately so the resumed game can continue.
    if (resumed && !gameOver && cs.turn == CH_BLACK) {
        SetStatus("AI thinking...");
        lv_refr_now(nullptr);
        ChessMove ai = BestBlackMove(cs);
        legalCount = 0;
        GenerateLegal(cs, CH_BLACK, legalMoves, legalCount);
        if (legalCount > 0) {
            ApplyMove(cs, ai);
            RefreshBoard();
            FinishCheckState(CH_WHITE);
        } else {
            FinishCheckState(CH_BLACK);
        }
        SaveChess();
    }

    MakeBottomNav(root, PAGE_CHESS);
}
