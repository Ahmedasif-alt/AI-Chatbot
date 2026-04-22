const chatContainer = document.getElementById('chat-container');
const messageInput = document.getElementById('message-input');
const sendButton = document.getElementById('send-button');
const thinkingIndicator = document.getElementById('thinking-indicator');

// Function to add a message to the chat
function addMessage(sender, text) {
    const msgDiv = document.createElement('div');
    msgDiv.classList.add('message');
    msgDiv.textContent = text;

    if (sender === 'user') {
        msgDiv.classList.add('user-msg');
    } else if (sender === 'bot') {
        msgDiv.classList.add('bot-msg');
    } else {
        // Assume 'error' for any other sender type
        msgDiv.classList.add('error-msg');
    }

    chatContainer.appendChild(msgDiv);
    // Scroll to the bottom
    chatContainer.scrollTop = chatContainer.scrollHeight;
}

// Function to handle sending a message
function sendMessage() {
    const text = messageInput.value.trim();
    if (text === '') return;

    // 1. Display the user's message
    addMessage('user', text);
    messageInput.value = '';
    
    // 2. Show the "thinking" indicator
    thinkingIndicator.classList.remove('hidden');

    // 3. Send the message to the main process (which sends to C)
    // The window.electron object is exposed by preload.js
    window.electron.sendMessage(text);
}

// --- Event Listeners ---

// Send on button click
sendButton.addEventListener('click', sendMessage);

// Send on "Enter" key press
messageInput.addEventListener('keyup', (event) => {
    if (event.key === 'Enter') {
        sendMessage();
    }
});

// --- Listen for Replies from Main Process ---

// Listen for a 'bot-reply' event from main.js
window.electron.onReply((event, message) => {
    // 1. Hide the "thinking" indicator
    thinkingIndicator.classList.add('hidden');
    
    // 2. Display the bot's response
    addMessage('bot', message);
});

// Listen for a 'bot-error' event from main.js
window.electron.onError((event, error) => {
    // 1. Hide the "thinking" indicator
    thinkingIndicator.classList.add('hidden');
    
    // 2. Display the error message
    addMessage('error', error);
});

// Add a welcome message on load
addMessage('bot', 'Welcome! I am online and ready to chat.');