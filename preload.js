const { contextBridge, ipcRenderer } = require('electron');

// Expose a secure API to the renderer process (renderer.js)
contextBridge.exposeInMainWorld('electron', {
    // Send a message to main.js
    sendMessage: (message) => ipcRenderer.send('send-message', message),
    
    // Receive a reply from main.js
    onReply: (callback) => ipcRenderer.on('bot-reply', callback),
    
    // Receive an error from main.js
    onError: (callback) => ipcRenderer.on('bot-error', callback)
});