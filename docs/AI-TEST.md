# A local AI for IDEA and Ctrl+K? Tried on 1 January 2027, decided against

30 sentences, German and English, 15 for IDEA and 15 for Ctrl+K, worded freely on purpose, the rules of counting fixed before the first answer. A sentence counts only when everything in it is right.
The models turned the sentence into D4WN's own settings and commands (RTX 4070 Ti SUPER, llama.cpp b13880, 4 bit, three rounds each).

| | of 30 | typical answer |
| --- | --- | --- |
| D4WN 16.9, rules | 8 | at once |
| Qwen 3.5 9B | 21, 19, 20 | 0.6 s |
| Ajax 9B (made for the app Odysseus, run without it) | 18, 22, 17 | 0.7 s |
| Qwen 3.5 0.8B | 2, 1, 1 | 0.3 s |
| D4WN after it, better rules | 29 | at once |

The 29 flatter: the rules were improved with these sentences in sight. So two more rounds were written by somebody who did not know the rules. In the last one, unseen, IDEA went from 7 to 13 of 20 and Ctrl+K from 2 to 10 of 20;
what was missing there has been added since.

Why no AI: a 9B model is a download of almost 6 GB, needs about as much video memory and a server the user sets up, and it can be wrong with full confidence (Ajax wanted to delete the guitar when asked to delete a violin that is not there).
The 0.8B model is no use untrained. The rules are instant, run everywhere and say what they do not know.
