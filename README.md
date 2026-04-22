# AI Chatbot with Smart Memory
A desktop AI chatbot built with C and Electron.js for my 
Programming Fundamentals Lab project — 1st Semester, Data Science.

## How It Works
- The C backend first checks a local JSON memory store for answers
- If no match is found, it queries the Groq API (LLaMA 3.1)
- The Electron.js frontend wraps the C executable as a desktop GUI

## Tech Stack
- C (libcurl, cJSON)
- Groq API (LLaMA 3.1-8b-instant)
- Electron.js / Node.js
- HTML, CSS, JavaScript

## How to Run
1. Clone the repo
2. Run `npm install` to install Electron
3. Compile the C file: `gcc chatbot_smart_memory.c cJSON.c -o chatbot -lcurl`
4. Run `npm start` to launch the app
