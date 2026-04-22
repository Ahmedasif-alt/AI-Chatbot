#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include "cJSON.h"

#define MEMORY_FILE "memories.json"
#define MAX_RESPONSE_LEN 4096

// File Utilities 

char* read_file(const char* filename) {
    FILE* file = fopen(filename, "r");
    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    char* data = malloc(length + 1);
    fread(data, 1, length, file);
    data[length] = '\0';
    fclose(file);
    return data;
}

void write_file(const char* filename, const char* content) {
    FILE* file = fopen(filename, "w");
    if (!file) return;
    fwrite(content, 1, strlen(content), file);
    fclose(file);
}

//newly added
char* get_env_key(const char* filename, const char* key_name) {
    FILE* file = fopen(filename, "r");
    if (!file) return NULL;

    char line[256];
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\n")] = 0; // remove newline

        char* equals = strchr(line, '=');
        if (!equals) continue;

        *equals = '\0'; // split into key and value
        char* name = line;
        char* value = equals + 1;

        if (strcmp(name, key_name) == 0) {
            fclose(file);
            return strdup(value);
        }
    }

    fclose(file);
    return NULL;
}

//  JSON Memory Handling

char* lookup_memory(const char* user_input) {
    char* file_content = read_file(MEMORY_FILE);
    if (!file_content) return NULL;

    cJSON* root = cJSON_Parse(file_content);
    if (!root) {
        free(file_content);
        return NULL;
    }

    cJSON* item = NULL;
    cJSON_ArrayForEach(item, root) {
        const char* key = item->string;
        const char* value = cJSON_GetStringValue(item);
        if (!key || !value) continue;

        char key_copy[256];
        strncpy(key_copy, key, sizeof(key_copy));
        key_copy[255] = '\0';

        char* token = strtok(key_copy, "|");
        while (token) {
            if (strstr(user_input, token)) {
                char* response = strdup(value);
                cJSON_Delete(root);
                free(file_content);
                return response;
            }
            token = strtok(NULL, "|");
        }
    }

    cJSON_Delete(root);
    free(file_content);
    return NULL;
}

void add_memory(const char* new_key, const char* new_value) {
    char* file_content = read_file(MEMORY_FILE);
    cJSON* root = file_content ? cJSON_Parse(file_content) : cJSON_CreateObject();
    if (!root) root = cJSON_CreateObject();

    cJSON_AddStringToObject(root, new_key, new_value);

    char* updated = cJSON_Print(root);
    write_file(MEMORY_FILE, updated);

    free(updated);
    cJSON_Delete(root);
    if (file_content) free(file_content);
}

//  Groq API 

struct MemoryStruct {
    char* memory;
    size_t size;
};

size_t WriteMemoryCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct* mem = (struct MemoryStruct*)userp;
    char* ptr = realloc(mem->memory, mem->size + realsize + 1);
    if (ptr == NULL) return 0;
    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = '\0';
    return realsize;
}

char* query_groq_api(const char* prompt) {
    CURL* curl;
    CURLcode res;
    struct MemoryStruct chunk = { malloc(1), 0 };
    struct curl_slist* headers = NULL;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();
    if (!curl) {
        free(chunk.memory);
        return NULL;
    }

    //api key(hidden)
    char* api_key = get_env_key(".env", "GROQ_API_KEY");
    if (!api_key) {
        fprintf(stderr, "Error: GROQ_API_KEY not found in .env file\n");
        return NULL;
    }

    headers = curl_slist_append(headers, "Content-Type: application/json");
    char auth_header[256];
    snprintf(auth_header, sizeof(auth_header), "Authorization: Bearer %s", api_key);
    headers = curl_slist_append(headers, auth_header);

    char escaped_prompt[1024];
    int j = 0;
    for (int i = 0; prompt[i] != '\0' && j < (int)sizeof(escaped_prompt) - 1; i++) {
        if (prompt[i] == '\"') {
            escaped_prompt[j++] = '\\'; escaped_prompt[j++] = '\"';
        } else if (prompt[i] == '\\') {
            escaped_prompt[j++] = '\\'; escaped_prompt[j++] = '\\';
        } else if (prompt[i] == '\n') {
            escaped_prompt[j++] = '\\'; escaped_prompt[j++] = 'n';
        } else {
            escaped_prompt[j++] = prompt[i];
        }
    }
    escaped_prompt[j] = '\0';

    const char* api_url = "https://api.groq.com/openai/v1/chat/completions";
    char post_data[MAX_RESPONSE_LEN];
    snprintf(post_data, sizeof(post_data),
             "{\"model\": \"llama-3.1-8b-instant\", \"messages\": [{\"role\": \"user\", \"content\": \"%s\"}]}",
             escaped_prompt);

    curl_easy_setopt(curl, CURLOPT_URL, api_url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)&chunk);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        fprintf(stderr, "Groq API error: %s\n", curl_easy_strerror(res));
        fflush(stderr);
        free(chunk.memory);
        chunk.memory = NULL;
    }

    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    curl_global_cleanup();

    //newly added
    free(api_key);

    return chunk.memory;
}

// Main Loop 

int main() {
    char user_input[512];

    // Make stdout unbuffered
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("C AI Chatbot (Groq API + Smart Memory)\n");
    printf("----------------------------------------\n");

    while (1) {

        if (!fgets(user_input, sizeof(user_input), stdin)) break;
        user_input[strcspn(user_input, "\n")] = 0;

        if (strcmp(user_input, "exit") == 0) break;

        char* memory_response = lookup_memory(user_input);

        if (memory_response) {
            printf("Bot (memory): %s\n", memory_response);
            free(memory_response);
        } else {
            char* ai_response = query_groq_api(user_input);
            if (ai_response) {
                cJSON* root = cJSON_Parse(ai_response);
                if (root) {
                    cJSON* choices = cJSON_GetObjectItem(root, "choices");
                    if (choices && cJSON_IsArray(choices) && cJSON_GetArraySize(choices) > 0) {
                        cJSON* first = cJSON_GetArrayItem(choices, 0);
                        cJSON* message = cJSON_GetObjectItem(first, "message");
                        cJSON* content = NULL;
                        if (message) content = cJSON_GetObjectItem(message, "content");
                        if (!content) content = cJSON_GetObjectItem(first, "text");

                        if (content && cJSON_IsString(content)) {
                            printf("Bot (Groq): %s\n", content->valuestring);
                        } else {
                            printf("Bot (Groq): [Invalid content]\n");
                        }
                    } else {
                        printf("Bot (Groq): [No choices in response]\n");
                    }
                    cJSON_Delete(root);
                } else {
                    printf("Bot (Groq): [JSON parse error]\n");
                }
                free(ai_response);
            } else {
                printf("Bot: Groq unavailable. Adding local memory.\n");
                add_memory(user_input, "I couldn't reach Groq, but I'll remember your question.");
            }
        }
    }

    return 0;
}
