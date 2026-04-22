const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('path');
const { spawn } = require('child_process');

const EXECUTABLE_NAME = process.platform === 'win32' ? 'chatbot.exe' : './chatbot';

let mainWindow;
let chatbotProcess;

// BUFFER to store partial stdout chunks
let outputBuffer = "";

function createWindow() {
    mainWindow = new BrowserWindow({
        width: 800,
        height: 700,
        minWidth: 500,
        minHeight: 400,
        webPreferences: {
            preload: path.join(__dirname, 'preload.js'),
            contextIsolation: true,
            nodeIntegration: false,
        },
    });

    mainWindow.loadFile('index.html');
    startChatbot();
}

function startChatbot() {
    const executablePath = path.join(__dirname, EXECUTABLE_NAME);

    console.log('Spawning chatbot from:', executablePath);

    chatbotProcess = spawn(executablePath);

    chatbotProcess.on('error', (err) => {
        console.error('Spawn error:', err);
        mainWindow.webContents.send('bot-error', 'ERROR: Could not start chatbot.exe');
    });

    // Properly buffer multiline responses
    chatbotProcess.stdout.on('data', (data) => {
        outputBuffer += data.toString();

        // Process only when a newline completes the message
        if (outputBuffer.includes('\n')) {
            const lines = outputBuffer.split('\n');
            outputBuffer = lines.pop(); // keep the incomplete part

            lines.forEach((line) => {
                const clean = cleanBotOutput(line.trim());
                if (clean) mainWindow.webContents.send('bot-reply', clean);
            });
        }
    });

    chatbotProcess.stderr.on('data', (data) => {
        console.error(`C-Chatbot-Error: ${data}`);
        mainWindow.webContents.send('bot-error', `Backend Error: ${data}`);
    });

    chatbotProcess.on('close', (code) => {
        console.log(`C-Chatbot exited with code ${code}`);
        if (mainWindow) {
            mainWindow.webContents.send('bot-error', 'Bot process stopped. Please restart.');
        }
    });
}

// Clean up C program prefixes
function cleanBotOutput(line) {
    if (!line) return null;

    if (line.startsWith("You:")) return null;
    if (line.startsWith("C AI Chatbot")) return null;
    if (line.startsWith("---")) return null;

    if (line.startsWith("Bot (Groq): ")) return line.slice(12);
    if (line.startsWith("Bot (memory): ")) return line.slice(14);
    if (line.startsWith("Bot: ")) return line.slice(5);

    return line;
}

app.whenReady().then(createWindow);

app.on('window-all-closed', () => {
    if (process.platform !== 'darwin') app.quit();
});

app.on('before-quit', () => {
    if (chatbotProcess) {
        chatbotProcess.stdin.write('exit\n');
        chatbotProcess.kill();
    }
});

ipcMain.on('send-message', (event, message) => {
    if (!chatbotProcess) {
        return mainWindow.webContents.send('bot-error', 'Bot process not started.');
    }

    try {
        chatbotProcess.stdin.write(message + '\n');
    } catch (e) {
        console.error('Error writing to chatbot stdin:', e);
        mainWindow.webContents.send('bot-error', 'Error communicating with bot.');
    }
});
