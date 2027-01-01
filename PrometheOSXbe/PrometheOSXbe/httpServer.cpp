#include "httpServer.h"
#include "fileSystem.h"
#include "stringUtility.h"
#include "socketUtility.h"
#include "utils.h"

namespace {

SOCKADDR_IN mConnectionAddress;
uint64_t mListenSocket;
pointerVector<HttpClientSocket*>* mClientSockets = NULL;
int mPortIn;
int m_iXferPort;
uint64_t passive_socket;
bool mStopRequested;
bool mRxTxData;
bool mUploading;
HANDLE mListenThreadHandle;

const uint32_t uploadPassMax = 256 * 1024;
char mUploadBuffer[64 * 1024];

HttpOnGetCallback mOnGetCallback;
HttpOnPostCallback mOnPostCallback;
HttpOnResponseSentCallback mOnResponseSentCallback;
HttpOnUploadCallback mOnUploadCallback;
HttpOnDownloadCallback mOnDownloadCallback;

// Sizes here come from the network, so unlike the dataContainer constructors this returns NULL on failure
utils::dataContainer* tryCreateContainer(const char* source, uint32_t size, uint32_t copySize) {
    if (size == 0xFFFFFFFF || copySize > size) {
        return NULL;
    }
    char* data = (char*)malloc(size + 1);
    if (data == NULL) {
        return NULL;
    }
    if (copySize > 0) {
        memcpy(data, source, copySize);
    }
    data[size] = 0;

    utils::dataContainer* result = new utils::dataContainer();
    result->data = data;
    result->size = size;
    return result;
}
} // namespace

bool WINAPI httpServer::listenThread(LPVOID lParam) {
    while (mStopRequested == false) {
        refresh();
        if (!mRxTxData) Sleep(mUploading ? 1 : 50);
    }

    if (mListenSocket != INVALID_SOCKET) {
        int result = closesocket((SOCKET)mListenSocket);
        if (result != 0) {
            utils::debugPrint("Error: Close socket failed: %i\n", WSAGetLastError());
        }
        mListenSocket = INVALID_SOCKET;
    }

    for (unsigned int i = 0; i < mClientSockets->count(); ++i) {
        HttpClientSocket* clientSocket = mClientSockets->get(i);

        int result = socketUtility::endBrokerSocket(clientSocket->socket);
        if (result == EXIT_FAILURE) {
            utils::debugPrint("Error: Close socket failed: %i\n", WSAGetLastError());
        }
        clientSocket->socket = INVALID_SOCKET;
    }

    return false;
}

void httpServer::registerOnGetCallback(HttpOnGetCallback callback) {
    mOnGetCallback = callback;
}

void httpServer::removeOnGetCallback() {
    mOnGetCallback = NULL;
}

void httpServer::registerOnPostCallback(HttpOnPostCallback callback) {
    mOnPostCallback = callback;
}

void httpServer::removeOnPostCallback() {
    mOnPostCallback = NULL;
}

void httpServer::registerOnResponseSentCallback(HttpOnResponseSentCallback callback) {
    mOnResponseSentCallback = callback;
}

void httpServer::removeOnResponseSentCallback() {
    mOnResponseSentCallback = NULL;
}

void httpServer::registerOnUploadCallback(HttpOnUploadCallback callback) {
    mOnUploadCallback = callback;
}

void httpServer::registerOnDownloadCallback(HttpOnDownloadCallback callback) {
    mOnDownloadCallback = callback;
}

utils::dataContainer* httpServer::generateResponse(const int errorCode, const char* message) {
    utils::debugPrint("Response: %s\n", message);
    utils::dataContainer* dataContainer = new utils::dataContainer();
    dataContainer->data =
        stringUtility::formatString("HTTP/1.1 %i %s\r\nContent-Length: 0\r\n\r\n", errorCode, message);
    dataContainer->size = strlen(dataContainer->data);
    return dataContainer;
}

utils::dataContainer* httpServer::redirect() {
    utils::debugPrint("Redirect: index.html\n");
    utils::dataContainer* dataContainer = new utils::dataContainer();
    dataContainer->data = strdup("HTTP/1.1 301 Moved Permanently\r\nLocation: /index.html\r\n\r\n");
    dataContainer->size = strlen(dataContainer->data);
    return dataContainer;
}

void httpServer::init() {
    mStopRequested = false;
    mRxTxData = false;
    mUploading = false;

    mListenThreadHandle = NULL;

    mPortIn = 80;
    mClientSockets = new pointerVector<HttpClientSocket*>(true);

    utils::debugPrint("Socket server init on port %i\n", mPortIn);

    memset(&mConnectionAddress, 0, sizeof(SOCKADDR_IN));
    mConnectionAddress.sin_family = AF_INET;
    mConnectionAddress.sin_addr.s_addr = htonl(INADDR_ANY);
    mConnectionAddress.sin_port = htons(mPortIn);

    mListenSocket = socketUtility::createSocket(mConnectionAddress, true);
    if (mListenSocket == NULL) {
        return;
    }

    mListenThreadHandle = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)listenThread, 0, 0, NULL);
    if (mListenThreadHandle) {
        SetThreadPriority(mListenThreadHandle, THREAD_PRIORITY_HIGHEST);
    }
}

void httpServer::close() {
    mStopRequested = true;
    mRxTxData = false;
    WaitForSingleObject(mListenThreadHandle, INFINITE);
    CloseHandle(mListenThreadHandle);
}

RequestBody* httpServer::getRequestBody(utils::dataContainer* input, uint32_t& index) {
    char* request = NULL;
    char* requestVerb = NULL;
    char* requestPath = NULL;
    char* requestQuery = NULL;
    pointerVector<char*>* requestHeaders = NULL;
    pointerVector<char*>* requestParts = NULL;
    pointerVector<char*>* queryParts = NULL;
    RequestBody* result = NULL;

    request = getLine(input, index);
    utils::debugPrint("Request: %s\n", request);

    requestParts = stringUtility::split(request, " ", false);
    if (requestParts->count() != 3) {
        utils::debugPrint("Error: Unexpected request format");
        goto cleanup;
    }

    requestVerb = strdup(requestParts->get(0));
    requestPath = stringUtility::replace(requestParts->get(1), "/", "\\");
    requestQuery = strdup("");

    queryParts = stringUtility::split(requestPath, "?", false);
    if (queryParts->count() >= 2) {
        free(requestPath);
        requestPath = strdup(queryParts->get(0));
        free(requestQuery);
        requestQuery = strdup(queryParts->get(1));
    } else if (queryParts->count() == 1) {
        size_t pathLength = strlen(requestPath);
        if (pathLength > 0 && requestPath[pathLength - 1] == '?') {
            requestPath[pathLength - 1] = '\0';
        }
    }

    utils::debugPrint("Verb: %s\n", requestVerb);
    utils::debugPrint("Path: %s\n", requestPath);
    utils::debugPrint("Query: %s\n", requestQuery);

    result = new RequestBody();
    result->verb = strdup(requestVerb);
    result->path = strdup(requestPath);
    result->query = strdup(requestQuery);
    result->headers = getHeaders(input, index);

cleanup:

    free(request);
    free(requestVerb);
    free(requestPath);
    free(requestQuery);
    delete (requestHeaders);
    delete (requestParts);
    delete (queryParts);
    return result;
}

// True if the request is an upload to stream, or one that already failed
bool httpServer::beginUpload(HttpClientSocket* client) {
    if (mOnUploadCallback == NULL || client->contentLength == 0 ||
        !stringUtility::equals(client->requestBody->verb, "POST", false)) {
        return false;
    }

    char* path = mOnUploadCallback(client->requestBody->path, client->requestBody->query);
    if (path == NULL) {
        return false;
    }

    pointerVector<char*>* typeParts = getHeaderValueParts(client->requestBody->headers, "Content-Type:");
    char* boundary = NULL;
    if (typeParts->count() == 2 && stringUtility::equals(typeParts->get(0), "multipart/form-data", false)) {
        boundary = stringUtility::splitAfter(typeParts->get(1), "boundary=");
    }

    if (boundary == NULL || strlen(boundary) == 0) {
        client->dataOut = generateResponse(400, "Invalid Content-Type, expected 'multipart/form-data'");
    } else {
        client->upload = new fileUpload(path, boundary);
        if (!client->upload->isOpen()) {
            delete (client->upload);
            client->upload = NULL;
            client->dataOut = generateResponse(500, "Upload failed.");
        }
    }

    delete (typeParts);
    free(boundary);
    free(path);
    return true;
}

// True if the request is a download. The response starts with the header, the file follows in blocks
bool httpServer::beginDownload(HttpClientSocket* client) {
    if (mOnDownloadCallback == NULL) {
        return false;
    }

    char* path = mOnDownloadCallback(client->requestBody->path, client->requestBody->query);
    if (path == NULL) {
        return false;
    }

    client->download = new fileDownload(path);
    if (!client->download->isOpen()) {
        client->dataOut = generateResponse(404, "File not found.");
    } else {
        client->dataOut = new utils::dataContainer();
        client->dataOut->data = stringUtility::formatString(
            "HTTP/1.1 200 OK\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-cache\r\nContent-Type: "
            "application/octet-stream\r\nX-Content-Type-Options: nosniff\r\nContent-Length: %lu\r\n\r\n",
            client->download->remaining());
        client->dataOut->size = strlen(client->dataOut->data);
    }

    free(path);
    return true;
}

// Drains the socket up to a limit, so other clients still get a turn
void httpServer::receiveUpload(HttpClientSocket* client) {
    uint32_t taken = 0;
    while (taken < uploadPassMax && (uint32_t)client->totalReceived < client->contentLength) {
        int size = socketUtility::getAvailableDataSize(client->socket);
        if (size <= 0) {
            break;
        }
        if (size > (int)sizeof(mUploadBuffer)) {
            size = sizeof(mUploadBuffer);
        }
        const uint32_t remaining = client->contentLength - client->totalReceived;
        if ((uint32_t)size > remaining) {
            size = (int)remaining;
        }

        const int received = socketUtility::receiveSocketData(client->socket, mUploadBuffer, size);
        if (received <= 0) {
            break;
        }
        client->upload->feed(mUploadBuffer, received);
        client->totalReceived += received;
        taken += received;
    }
}

void httpServer::refresh() {
    int listenStatus = socketUtility::getReadStatus(mListenSocket);
    if (listenStatus == SOCKET_ERROR) {
        utils::debugPrint("Error: Socket status failed: %i\n", WSAGetLastError());
        return;
    }

    // utils::debugPrint("read status = %i\n", listenStatus);

    while (listenStatus == 1) {
        int client_size = sizeof(sockaddr_in);

        HttpClientSocket* clientSocket = new HttpClientSocket();

        clientSocket->totalSent = 0;
        clientSocket->totalReceived = 0;
        clientSocket->socket = accept((SOCKET)mListenSocket, (struct sockaddr*)&clientSocket->address, &client_size);

        if (clientSocket->socket == INVALID_SOCKET) {
            const int acceptError = WSAGetLastError();
            delete (clientSocket);
            if (acceptError == WSAEWOULDBLOCK) {
                break;
            }
            utils::debugPrint("Error: Socket accept failed: %i\n", acceptError);
            return;
        }

        unsigned long nonBlocking = 1;
        if (ioctlsocket((SOCKET)clientSocket->socket, FIONBIO, &nonBlocking) == SOCKET_ERROR) {
            utils::debugPrint("Error: IO control client socket non-blocking failed: %i\n", WSAGetLastError());
        }

        int receiveBufferSize = sizeof(mUploadBuffer);
        setsockopt((SOCKET)clientSocket->socket, SOL_SOCKET, SO_RCVBUF, (char*)&receiveBufferSize, sizeof(int));

        mClientSockets->add(clientSocket);
        utils::debugPrint("Connected client: %i\n", (int)mClientSockets->count());

        listenStatus = socketUtility::getReadStatus(mListenSocket);
        if (listenStatus == SOCKET_ERROR) {
            utils::debugPrint("Error: Socket status failed: %i\n", WSAGetLastError());
            return;
        }
    }

    // Read incoming socket data

    for (unsigned int i = 0; i < mClientSockets->count(); ++i) {
        HttpClientSocket* current_client = mClientSockets->get(i);

        const int status = socketUtility::getReadStatus(current_client->socket);
        if (status == SOCKET_ERROR) {
            const int result = socketUtility::endBrokerSocket(current_client->socket);
            if (result == EXIT_FAILURE) {
                utils::debugPrint("Error: Socket end failed: %i\n", WSAGetLastError());
            }
            current_client->socket = INVALID_SOCKET;
            continue;
        }

        if (status == 1) {
            const int available_data_size = socketUtility::getAvailableDataSize(current_client->socket);
            if (available_data_size <= 0) {
                // Readable with no data means the client closed, keep the socket only if a response is still to be sent
                if (current_client->dataOut == NULL) {
                    const int result = socketUtility::endBrokerSocket(current_client->socket);
                    if (result == EXIT_FAILURE) {
                        utils::debugPrint("Error: Socket end failed: %i\n", WSAGetLastError());
                    }
                    current_client->socket = INVALID_SOCKET;
                }
            } else {
                if (current_client->requestBody == NULL) {
                    utils::debugPrint("Body size = %lu\n", available_data_size);

                    utils::dataContainer* dataContainer = tryCreateContainer(NULL, available_data_size, 0);
                    if (dataContainer == NULL) {
                        continue;
                    }

                    const int bytes_received = socketUtility::receiveSocketData(
                        current_client->socket, dataContainer->data, available_data_size);
                    if (bytes_received == -1) {
                        delete (dataContainer);
                        continue;
                    }

                    uint32_t index = 0;
                    current_client->requestBody = getRequestBody(dataContainer, index);

                    if (current_client->requestBody == NULL) {
                        delete (dataContainer);
                        continue;
                    }

                    utils::debugPrint("Body size vs index) = %lu, index = %lu, diff = %lu\n", available_data_size,
                        index, available_data_size - index);

                    pointerVector<char*>* contentLengthParts =
                        getHeaderValueParts(current_client->requestBody->headers, "Content-Length:");
                    if (contentLengthParts->count() == 1) {
                        const int contentLength = stringUtility::toInt(contentLengthParts->get(0));
                        if (contentLength < 0) {
                            current_client->dataOut = generateResponse(400, "Invalid Content-Length");
                        } else {
                            current_client->contentLength = contentLength;
                        }
                    }

                    if (current_client->dataOut == NULL && beginUpload(current_client)) {
                        if (current_client->upload != NULL) {
                            uint32_t size = available_data_size - index;
                            if (size > current_client->contentLength) {
                                size = current_client->contentLength;
                            }
                            current_client->upload->feed(dataContainer->data + index, size);
                            current_client->totalReceived = size;
                        }
                    } else if (current_client->contentLength > 0) {
                        // Never take more than the declared length, the body buffer is sized from it
                        uint32_t bytesToCopy = available_data_size - index;
                        if (bytesToCopy > current_client->contentLength) {
                            bytesToCopy = current_client->contentLength;
                        }
                        current_client->dataIn = tryCreateContainer(
                            dataContainer->data + index, current_client->contentLength, bytesToCopy);
                        if (current_client->dataIn == NULL) {
                            current_client->dataOut = generateResponse(413, "Request too large");
                        } else {
                            current_client->totalReceived = bytesToCopy;
                        }
                    }

                    delete (dataContainer);
                    delete (contentLengthParts);
                } else if (current_client->upload != NULL) {
                    receiveUpload(current_client);
                } else {
                    uint32_t used = current_client->totalReceived;
                    uint32_t remaining = current_client->dataIn == NULL ? 0 : current_client->contentLength - used;
                    if (remaining == 0) {
                        // Discard anything sent beyond the declared length
                        char discard[512];
                        socketUtility::receiveSocketData(current_client->socket, discard, sizeof(discard));
                        continue;
                    }

                    uint32_t bytesToReceive = available_data_size;
                    if (bytesToReceive > remaining) {
                        bytesToReceive = remaining;
                    }
                    const int bytes_received = socketUtility::receiveSocketData(
                        current_client->socket, (char*)(&current_client->dataIn->data[used]), bytesToReceive);
                    if (bytes_received == -1) {
                        continue;
                    }
                    current_client->totalReceived += bytes_received;
                    utils::debugPrint("Total Received %lu\n", current_client->totalReceived);
                }
            }
        }
    }

    mUploading = false;
    for (unsigned int i = 0; i < mClientSockets->count(); ++i) {
        mUploading = mUploading || mClientSockets->get(i)->upload != NULL;
    }

    // Build responses for ready clients

    for (unsigned int i = 0; i < mClientSockets->count(); ++i) {
        HttpClientSocket* current_client = mClientSockets->get(i);

        if (current_client->socket == INVALID_SOCKET) {
            continue;
        }

        if (current_client->requestBody != NULL && current_client->totalReceived == current_client->contentLength &&
            current_client->dataOut == NULL) {
            if (current_client->upload != NULL) {
                current_client->dataOut = current_client->upload->finish() ? generateResponse(200, "OK")
                                                                          : generateResponse(500, "Upload failed.");
                delete (current_client->upload);
                current_client->upload = NULL;
            } else if (stringUtility::equals(current_client->requestBody->verb, "GET", false)) {
                if (!beginDownload(current_client)) {
                    current_client->dataOut = processGet(current_client->requestBody);
                }
            } else if (stringUtility::equals(current_client->requestBody->verb, "POST", false)) {
                current_client->dataOut = processPost(current_client->requestBody, current_client->dataIn);
            } else {
                char* errorMessage =
                    stringUtility::formatString("Unsupported Verb %s", current_client->requestBody->verb);
                current_client->dataOut = generateResponse(405, errorMessage);
                free(errorMessage);
            }

            utils::debugPrint("Sending data of size %i\n", current_client->dataOut->size);
        }
    }

    // Send responses incrementally so other clients can progress in the same refresh cycle

    for (unsigned int i = 0; i < mClientSockets->count(); ++i) {
        HttpClientSocket* current_client = mClientSockets->get(i);

        if (current_client->socket == INVALID_SOCKET || current_client->dataOut == NULL) {
            continue;
        }

        uint32_t remaining = current_client->dataOut->size - current_client->totalSent;
        if (remaining > 0) {
            const int bytes_sent = socketUtility::sendSocketData(current_client->socket,
                (const char*)&current_client->dataOut->data[current_client->totalSent], remaining);
            if (bytes_sent == -1) {
                const int socketError = WSAGetLastError();
                if (socketError == WSAWOULDBLOCK) {
                    continue;
                }

                const int closeResult = socketUtility::endBrokerSocket(current_client->socket);
                if (closeResult == EXIT_FAILURE) {
                    utils::debugPrint("Error: Socket end failed: %i\n", WSAGetLastError());
                }
                current_client->socket = INVALID_SOCKET;
                continue;
            }

            current_client->totalSent += bytes_sent;
        }

        if (current_client->totalSent >= current_client->dataOut->size) {
            // A download carries on with the next block. A failed read closes early, short of Content-Length
            if (current_client->download != NULL && current_client->download->remaining() > 0) {
                utils::dataContainer* block = current_client->download->next();
                if (block != NULL) {
                    delete (current_client->dataOut);
                    current_client->dataOut = block;
                    current_client->totalSent = 0;
                    continue;
                }
            }

            utils::debugPrint("Data sent\n");

            const int closeResult = socketUtility::endBrokerSocket(current_client->socket);
            if (closeResult == EXIT_FAILURE) {
                utils::debugPrint("Error: Socket end failed: %i\n", WSAGetLastError());
            }
            current_client->socket = INVALID_SOCKET;

            if (mOnResponseSentCallback != NULL) {
                mOnResponseSentCallback();
            }
        }
    }

    // Remove finished sockets

    if (mClientSockets->count() > 0) {
        for (size_t i = mClientSockets->count(); i-- > 0;) {
            HttpClientSocket* current_client = mClientSockets->get(i);
            if (current_client->socket == INVALID_SOCKET) {
                mClientSockets->remove(i);
            }
        }
    }

    // Poll without the idle sleep while any response is still being sent
    mRxTxData = false;
    for (unsigned int i = 0; i < mClientSockets->count(); ++i) {
        mRxTxData = mRxTxData || mClientSockets->get(i)->dataOut != NULL;
    }
}

char* httpServer::getLine(utils::dataContainer* input, uint32_t& index) {
    uint32_t length = 0;
    for (uint32_t i = index; i < input->size; i++) {
        if (input->data[i] == '\r') {
            continue;
        }
        if (input->data[i] == '\n') {
            break;
        }
        length++;
    }

    char* result = (char*)malloc(length + 1);

    uint32_t offset = 0;
    for (uint32_t i = index; i < input->size; i++) {
        index = i + 1;
        if (input->data[i] == '\r') {
            continue;
        }
        if (input->data[i] == '\n') {
            break;
        }
        result[offset] = input->data[i];
        offset++;
    }

    result[length] = 0;
    return result;
}

pointerVector<char*>* httpServer::getHeaders(utils::dataContainer* input, uint32_t& index) {
    pointerVector<char*>* headers = new pointerVector<char*>(false);
    while (index < input->size) {
        char* line = getLine(input, index);
        if (strlen(line) == 0) {
            free(line);
            break;
        }
        utils::debugPrint("Header: %s\n", line);
        headers->add(line);
    }
    return headers;
}

pointerVector<char*>* httpServer::getHeaderValueParts(pointerVector<char*>* headers, const char* header) {
    pointerVector<char*>* result = new pointerVector<char*>(false);

    for (uint32_t i = 0; i < headers->count(); i++) {
        if (stringUtility::startsWith(headers->get(i), header, true) == false) {
            continue;
        }

        char* temp = stringUtility::substr(headers->get(i), strlen(header), -1);
        char* headerValue = stringUtility::trim(temp, ' ');

        pointerVector<char*>* headerValueParts = stringUtility::split(headerValue, ";", true);

        for (uint32_t j = 0; j < headerValueParts->count(); j++) {
            utils::debugPrint("HeaderValuePart for %s %s\n", header, headerValueParts->get(j));
            result->add(strdup(headerValueParts->get(j)));
        }

        free(temp);
        free(headerValue);
        delete (headerValueParts);

        return result;
    }

    return result;
}

utils::dataContainer* httpServer::processGet(RequestBody* requestBody) {
    utils::dataContainer* getResponse = NULL;
    char* extension = NULL;
    char* mimeType = NULL;
    char* contentLength = NULL;
    char* header = NULL;

    if (mOnGetCallback != NULL) {
        getResponse = mOnGetCallback(requestBody->path, requestBody->query);
    } else {
        getResponse = generateResponse(404, "Not found");
    }

    free(extension);
    free(mimeType);
    free(contentLength);
    free(header);
    return getResponse;
}

utils::dataContainer* httpServer::processPost(RequestBody* requestBody, utils::dataContainer* input) {
    utils::dataContainer* postResponse = NULL;
    pointerVector<char*>* contentTypeParts = NULL;
    pointerVector<char*>* contentLengthParts = NULL;
    pointerVector<FormPart*>* formParts = NULL;
    char* boundary = NULL;
    char* boundaryDelimiter = NULL;

    contentTypeParts = getHeaderValueParts(requestBody->headers, "Content-Type:");
    if (contentTypeParts->count() != 2) {
        postResponse = generateResponse(500, "Unexpected Content-Type format");
        goto cleanup;
    }

    contentLengthParts = getHeaderValueParts(requestBody->headers, "Content-Length:");
    if (contentLengthParts->count() != 1) {
        postResponse = generateResponse(500, "Unexpected Content-Length format");
        goto cleanup;
    }

    uint32_t contentLength = stringUtility::toInt(contentLengthParts->get(0));

    if (stringUtility::equals(contentTypeParts->get(0), "multipart/form-data", false) == false) {
        postResponse = generateResponse(500, "Invalid Content-Type, expected 'multipart/form-data'");
        goto cleanup;
    }

    boundary = stringUtility::splitAfter(contentTypeParts->get(1), "boundary=");
    if (strlen(boundary) == 0) {
        postResponse = generateResponse(500, "Unexpected boundary format");
        goto cleanup;
    }

    boundaryDelimiter = stringUtility::formatString("--%s", boundary);

    if (input == NULL || input->size < strlen(boundaryDelimiter)) {
        postResponse = generateResponse(400, "Invalid request body");
        goto cleanup;
    }

    formParts = new pointerVector<FormPart*>(true);

    uint32_t index = stringUtility::find(input->data, input->size, 0, boundaryDelimiter, false);
    while (index != StringNotFouund) {
        index += strlen(boundaryDelimiter) + 2;
        pointerVector<char*>* formHeaders = getHeaders(input, index);

        uint32_t startPos = index;
        index = stringUtility::find(input->data, input->size, index, boundaryDelimiter, false);
        if (index == StringNotFouund) {
            delete (formHeaders);
            break;
        }

        if (index - startPos < 2) {
            delete (formHeaders);
            postResponse = generateResponse(400, "Invalid form data");
            goto cleanup;
        }

        uint32_t bodyLength = (index - startPos) - 2;
        utils::dataContainer* formData = tryCreateContainer(input->data + startPos, bodyLength, bodyLength);
        if (formData == NULL) {
            delete (formHeaders);
            postResponse = generateResponse(413, "Request too large");
            goto cleanup;
        }

        FormPart* formPart = new FormPart(formHeaders, formData);
        formParts->add(formPart);
    }

    for (int i = 0; i < (int)formParts->count(); i++) {
        FormPart* part = formParts->get(i);
        utils::debugPrint("Form part length = %lu\n", part->body->size);
        utils::debugPrint("Form part text = %s\n", part->body->data);
    }

    if (mOnPostCallback != NULL) {
        postResponse = mOnPostCallback(requestBody->path, requestBody->query, formParts);
        goto cleanup;
    } else {
        postResponse = generateResponse(404, "Not found");
        goto cleanup;
    }

cleanup:
    delete (contentTypeParts);
    delete (contentLengthParts);
    delete (formParts);
    free(boundary);
    free(boundaryDelimiter);
    return postResponse;
}

char* httpServer::getMimeType(const char* extension) {
    char* result = NULL;

    char* lowerExtension = stringUtility::lowerCase(extension);

    if (strcmp(lowerExtension, ".html") == 0) {
        result = strdup("text/html; charset=utf-8");
    } else if (strcmp(lowerExtension, ".gif") == 0) {
        result = strdup("image/gif");
    } else if (strcmp(lowerExtension, ".jpg") == 0) {
        result = strdup("image/jpeg");
    } else if (strcmp(lowerExtension, ".png") == 0) {
        result = strdup("image/png");
    } else if (strcmp(lowerExtension, ".svg") == 0) {
        result = strdup("image/svg+xml");
    } else if (strcmp(lowerExtension, ".ico") == 0) {
        result = strdup("image/vnd.microsoft.icon");
    } else if (strcmp(lowerExtension, ".css") == 0) {
        result = strdup("text/css; charset=utf-8");
    } else if (strcmp(lowerExtension, ".txt") == 0) {
        result = strdup("text/plain; charset=utf-8");
    } else if (strcmp(lowerExtension, ".js") == 0) {
        result = strdup("text/javascript; charset=utf-8");
    } else if (strcmp(lowerExtension, ".json") == 0) {
        result = strdup("application/json; charset=utf-8");
    } else {
        result = strdup("application/octet-stream");
    }

    free(lowerExtension);
    return result;
}
