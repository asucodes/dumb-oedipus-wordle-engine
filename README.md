# dumb wordle engine written in C++

solves wordle by burning the first 4 guesses on fixed openers, then ranking what's left.

created by asucodes/1petaflop

## how it works

openers:

```
JUMPY
FLOCK
GRIND
WHEAT
```

20 unique letters. whatever didn't show up green or yellow is grayed out automatically.

after that, the word list gets filtered:

1. greens match position
2. yellows exist but not at the position you saw them
3. min letter counts from green+yellow hold
4. gray letters don't show up more than confirmed

survivors get scored by positional letter frequency inside the remaining pool. high score = letters that show up a lot at those spots among candidates. pick the top one for guess 5. feed back results, same filter/rank for guess 6.

v1 includes openers + filter + freq. might release v2 including entropy trees later. stay tuned ^_^

## run

cli:

```
g++ -std=c++17 -O2 wordle_engine.cpp -o wordle_engine
./wordle_engine
# or: ./wordle_engine /path/to/WordList.csv
```

web (needs `websockets`):

```
pip install websockets
python3 wordle_server.py
# open http://localhost:8080
```

## input format

green: 5 chars, letter if known, `.` if not

```
.r..d
```

yellow: letter stuck to the position it appeared at (1-indexed)

```
R4T2E3
```

means R not at 4, T not at 2, E not at 3 (but all three are in the word).

gray after openers is automatic. after guess 5 you type the gray letters yourself.

## files

| file | what |
|------|------|
| `wordle_engine.cpp` | cli solver |
| `wordle_server.py` | http + websocket frontend |
| `index.html` | browser terminal ui (optional) |
| `WordList.csv` | ~15k five-letter words |

## notes

- not trying to beat hard mode or play optimally every day. the openers are fixed on purpose.
- score is positional freq of survivors, not full info gain. usually good enough once you're down to a few dozen words.
- letters never probed by the openers: B Q S V X Z
