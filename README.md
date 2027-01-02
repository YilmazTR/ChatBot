# ChatBot

A question-answering program for the terminal, written in C with no outside libraries. It speaks English and Turkish.

Its own answers come from matching the words in your question to a text file of topics. It is not an AI model, but it can optionally pass questions it cannot answer to one running on your computer.

## Build and run

You need a C compiler and `make` on macOS, Linux or WSL.

    make test
    make
    ./chatbot              # English
    ./chatbot --lang tr    # Türkçe

## What it can do

| Feature | Example |
| --- | --- |
| Answer questions, allowing for small typing mistakes | `what is phising` |
| Follow up on the last topic | `tell me more`, `why?` |
| Suggest a topic when it is unsure | `is my english ok` |
| Work out sums | `(2 + 3) * 4`, `20% of 150`, `12 çarpı 8 kaç eder?` |
| Tell the time and remember your name for the session | `what time is it`, `my name is Ada` |
| Learn new answers | `teach: capital of canada \| Ottawa. \| It is in Ontario.` |

Commands: `/topics`, `/forget keyword`, `/help` and `bye`. In Turkish: `/konular`, `/unut`, `/yardım`, `öğret:` and `hoşça kal`.

## Optional AI answers

With [Ollama](https://ollama.com) running and a model downloaded:

    ./chatbot --ai llama3.2

ChatBot still uses its own answers first. It asks the model only when it has none, and labels those replies `AI:`. AI answers can be wrong.

ChatBot connects only to Ollama at `127.0.0.1` and refuses model names ending in `cloud`. Use `--ai-port` if Ollama uses a different port.

## Your data

- Built-in topics are in `knowledge.txt` and `knowledge.tr.txt`, one per line: `keywords | answer | follow-up`.
- Answers you teach it are saved in `learned.txt` or `learned.tr.txt`, which Git ignores. Use `--learned FILE` to choose another file.
- To use your own topics, give the file name: `./chatbot my-topics.txt`.
- Conversations are not saved.

## Files

| File | Purpose |
| --- | --- |
| `main.c` | Conversation loop, options and commands |
| `chatbot.c` | Topic matching, teaching and replies |
| `text.c` | Turkish letters, word and typing-mistake matching |
| `calc.c` | Calculator |
| `ai.c` | Connection to Ollama |
| `test_chatbot.c` | Tests |

`sample.c` is a separate practice program.
