# A local AI for IDEA and Ctrl+K? Tested on 1 January 2027

The question: can a model on the user's own computer turn free sentences into D4WN's own settings (IDEA) and commands (SAY IT, Ctrl+K)?
The model never writes notes and never touches the song: it only fills in `IdeaChoice` / `say::Action`, as JSON forced by a schema.

30 sentences, German and English, 15 for IDEA and 15 for Ctrl+K, most of them worded freely on purpose. The rules were fixed before the first answer;
a sentence counts only when everything in it is right. Three rounds (temperature 0, 0.6, 0.6), RTX 4070 Ti SUPER, llama.cpp b13880 (Vulkan), all models 4 bit.

| | IDEA (15) | Ctrl+K (15) | all (30), three rounds | typical answer |
| --- | --- | --- | --- | --- |
| D4WN 16.8 without AI | 6 | 2 | 8 | at once |
| Qwen 3.5 9B | 7-8 | 12-13 | 21, 19, 20 | 0.6 s |
| Ajax 9B (made for the app Odysseus, run here without it and its router) | 6-7 | 11-15 | 18, 22, 17 | 0.7 s |
| Qwen 3.5 0.8B | 0-1 | 1 | 2, 1, 1 | 0.3 s, on 4 CPU cores 1.7 s |
| D4WN first, Qwen 3.5 9B only for what D4WN does not fully understand | | | 23, 21, 22 | |

What came out:
- Qwen and Ajax are level in hits (30 sentences cannot tell 20 from 19). Qwen is the safer one: "loesch die Geige" (there is none) made Ajax remove the guitar in 2 of 3 rounds, Qwen asked back every time.
- The 0.8B model is worse than D4WN without AI. Not usable untrained.
- D4WN's own rules stay first: "synthwave chords in a minor" and "mute alles ausser drums" they get right, Qwen in none of three rounds.
- Both 9B models share mistakes the prompt may cure: Percussion added to Drums, "in a minor" not read as a key, Afro House for Amapiano. Check any new prompt with NEW sentences, not with these 30.
- Not tested: whether the sound stays clean while a model works on the same graphics card. Video memory, estimated from the total on the card: about 5.5 GB for Qwen 9B, 6.5 GB for Ajax.

If it gets built: an option in SETUP, off by default, an address of a local server (LM Studio, Ollama, llama.cpp all speak `/v1/chat/completions`), nothing shipped with D4WN. Rules first, then the model,
always with the preview that SAY IT has already; `remove` never without a question; an answer with a question in it does nothing.

Again: `python3 tools/aitest/make.py DIR` writes the requests to DIR/fragen, `start.cmd.txt` (as .cmd, CRLF, next to them) loads and asks the models on Windows, `python3 tools/aitest/score.py DIR/ergebnisse -v` counts.
