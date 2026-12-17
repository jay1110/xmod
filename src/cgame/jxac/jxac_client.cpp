#include <bgame/impl.h>
#include <cgame/client_command_transport.h>
#include <bgame/jxac_common.h>
#include <bgame/jxac_command.h>
#include <bgame/reliable_budget.h>
#include <cgame/jxac/jxac_client.h>
#include <cgame/jxac/jxac_screenshot.h>
#include <cgame/jxac/jxac_modules.h>
#include <cgame/jxac/jxac_memory.h>
#include <cgame/jxac/jxac_antitamper.h>
#include <cgame/jxac/jxac_tcp_client.h>
#include <cgame/jxac/jxac_opengl.h>

namespace jxac {

///////////////////////////////////////////////////////////////////////////////

// Screenshot chunk queue structure
struct ScreenshotChunk {
    int chunkNum;
    int bytesToSend;
    char hexData[XMOD_JXAC_COMMAND_HEX_SIZE];
};

// Screenshot state tracking
static int screenshotRequestTime = 0;
static int screenshotQuality = 85;

#define MAX_CHUNK_QUEUE XMOD_JXAC_UDP_QUEUE_CAPACITY
static ScreenshotChunk chunkQueue[MAX_CHUNK_QUEUE];
static int chunkQueueHead = 0;  // Next chunk to send
static int chunkQueueTail = 0;  // Next free slot
static int chunkQueueCount = 0;
static qboolean screenshotTransferActive = qfalse;
static XmodReliableBudget bulkCommandBudget;

// Static state
static qboolean initialized = qfalse;
static qboolean enabled = qtrue;
static int lastHeartbeat = 0;
static qboolean initialHeartbeatPending = qtrue;
static qboolean screenshotPending = qfalse;
static uint32_t lastModuleScan = 0;
static qboolean initialModuleScanDone = qfalse;
static qboolean clientFrameTimeKnown = qfalse;
static int lastClientFrameTime = 0;

// Deferred screenshot capture (for Android - must run on GL thread)
// On Android, OpenGL context is thread-specific. Server commands run on a different thread.
// We set a flag here and do the actual capture in frame() which runs on the GL thread.
static qboolean screenshotCaptureDeferred = qfalse;
static int deferredScreenshotQuality = 85;
static qboolean captureInProgress = qfalse;
static qboolean captureReentered = qfalse;

// TCP connection state
static qboolean tcpConnected = qfalse;
static int tcpConnectAttempts = 0;
static int lastTcpConnectAttempt = 0;
#define TCP_CONNECT_RETRY_INTERVAL  10000  // 10 seconds between retries
#define TCP_MAX_CONNECT_ATTEMPTS    5

// Screenshot buffer for TCP transfer
static unsigned char* screenshotBuffer = NULL;
static int screenshotBufferSize = 0;

// Detect modules loaded after connecting without flooding reliable commands.
#define JXAC_MODULE_SCAN_INTERVAL 30000
#define JXAC_SCREENSHOT_TIMEOUT 5000  // 5 seconds timeout for screenshot capture

///////////////////////////////////////////////////////////////////////////////

// Helper: Check if JXAC is enabled on server
static qboolean isServerJxacEnabled() {
    return cvars::bg_jxacEnabled.ivalue ? qtrue : qfalse;
}

// Helper: Check if module scan is enabled on server
static qboolean isModuleScanEnabled() {
    return cvars::bg_jxacModuleScan.ivalue ? qtrue : qfalse;
}

// Helper: Check if anti-tamper is enabled on server
static qboolean isAntiTamperEnabled() {
    return cvars::bg_jxacAntiTamper.ivalue ? qtrue : qfalse;
}

// Helper: Get server IP and port for TCP connection
static qboolean getServerInfo(char* ip, int ipSize, int* port) {
    // Get server address from cl_currentServerAddress CVAR
    char serverAddr[256];
    trap_Cvar_VariableStringBuffer("cl_currentServerAddress", serverAddr, sizeof(serverAddr));
    
    if (!serverAddr[0]) {
        return qfalse;
    }
    
    // Parse IP:port format
    char* colonPos = strchr(serverAddr, ':');
    if (colonPos) {
        int ipLen = colonPos - serverAddr;
        if (ipLen >= ipSize) ipLen = ipSize - 1;
        memcpy(ip, serverAddr, ipLen);
        ip[ipLen] = '\0';
        *port = atoi(colonPos + 1);
    } else {
        Q_strncpyz(ip, serverAddr, ipSize);
        *port = 27960;  // Default port
    }
    
    return qtrue;
}

///////////////////////////////////////////////////////////////////////////////

void Client::init() {
    if ( initialized ) {
        shutdown();
    }
    
    initialized = qtrue;
    enabled = qtrue;
    lastHeartbeat = 0;
    initialHeartbeatPending = qtrue;
    screenshotPending = qfalse;
    chunkQueueHead = 0;
    chunkQueueTail = 0;
    chunkQueueCount = 0;
    screenshotTransferActive = qfalse;
    bulkCommandBudget.reset();
    clearModuleQueue();
    clearMemoryScan();
    AntiTamper::shutdown();
    screenshotCaptureDeferred = qfalse;
    captureInProgress = captureReentered = qfalse;
    lastModuleScan = 0;
    initialModuleScanDone = qfalse;
    clientFrameTimeKnown = qfalse;
    screenshotRequestTime = 0;
    screenshotQuality = 85;
    
    // TCP state
    tcpConnected = qfalse;
    tcpConnectAttempts = 0;
    lastTcpConnectAttempt = 0;
    screenshotBuffer = NULL;
    screenshotBufferSize = 0;
    
    // Note: Anti-tamper and module scan are initialized based on server settings
    // which are received via configstring. The actual work happens in frame().
}

///////////////////////////////////////////////////////////////////////////////

void Client::shutdown() {
    captureInProgress = captureReentered = qfalse;
    if ( !initialized ) {
        return;
    }
    
    // Disconnect TCP
    TcpClient::disconnect();
    tcpConnected = qfalse;
    
    // Free screenshot buffer
    if (screenshotBuffer) {
        free(screenshotBuffer);
        screenshotBuffer = NULL;
        screenshotBufferSize = 0;
    }
    
    initialized = qfalse;
    enabled = qfalse;
    bulkCommandBudget.reset();
    clearModuleQueue();
    clearMemoryScan();
    AntiTamper::shutdown();
    initialModuleScanDone = clientFrameTimeKnown = qfalse;
    screenshotPending = screenshotTransferActive = screenshotCaptureDeferred = qfalse;
    chunkQueueCount = 0;
}

///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////

void Client::frame() {
    // A capture hook can redraw the game recursively to substitute a clean
    // image. Do not multiply scanner/heartbeat work inside that nested frame.
    if (captureInProgress) {
        captureReentered = qtrue;
        return;
    }
    if ( !initialized || !enabled ) {
        return;
    }

    // Native/wasm clients can retain static state across map and renderer
    // restarts. A new game timeline must not retain queued detections/reports.
    if (clientFrameTimeKnown && cg.time < lastClientFrameTime) {
        clearModuleQueue();
        clearMemoryScan();
        AntiTamper::shutdown();
        initialModuleScanDone = qfalse;
        initialHeartbeatPending = qtrue;
        bulkCommandBudget.reset();
    }
    lastClientFrameTime = cg.time;
    clientFrameTimeKnown = qtrue;
    
    // Check if server has JXAC enabled - if not, skip all JXAC processing
    // This prevents lag from sending commands when server doesn't need them
    if ( !isServerJxacEnabled() ) {
        // Clear any pending state when server disables JXAC
        screenshotPending = qfalse;
        screenshotTransferActive = qfalse;
        screenshotCaptureDeferred = qfalse;
        captureInProgress = captureReentered = qfalse;
        chunkQueueCount = 0;
        bulkCommandBudget.reset();
        clearModuleQueue();
        clearMemoryScan();
        AntiTamper::shutdown();
        initialModuleScanDone = qfalse;
        initialHeartbeatPending = qtrue;
        // Disconnect TCP if connected
        if (tcpConnected) {
            TcpClient::disconnect();
            tcpConnected = qfalse;
        }
        return;
    }
    
    // Manage TCP connection for screenshot transfer
    if (!TcpClient::isConnected()) {
        // Try to connect if we haven't exhausted retries
        if (tcpConnectAttempts < TCP_MAX_CONNECT_ATTEMPTS) {
            if (cg.time - lastTcpConnectAttempt > TCP_CONNECT_RETRY_INTERVAL || lastTcpConnectAttempt == 0) {
                char serverIP[64];
                int serverPort;
                if (getServerInfo(serverIP, sizeof(serverIP), &serverPort)) {
                    TcpClient::connect(serverIP, serverPort);
                    tcpConnectAttempts++;
                    lastTcpConnectAttempt = cg.time;
                }
            }
        }
        tcpConnected = qfalse;
    } else {
        if (!tcpConnected) {
            tcpConnected = qtrue;
            tcpConnectAttempts = 0;  // Reset on successful connection
        }
    }
    
    // Process TCP client (handles connect/transfer state)
    TcpClient::frame();
    
    // IMPORTANT: Process deferred screenshot capture HERE on the GL thread
    // On Android, OpenGL context is thread-specific. handleScreenshotRequest() runs on
    // a different thread (server command thread), so we defer the actual capture to here.
    // This function (frame()) is called from CG_DrawActiveFrame which runs on the GL thread.
    if ( screenshotCaptureDeferred ) {
        screenshotCaptureDeferred = qfalse;
        captureScreenshot( deferredScreenshotQuality );
        if (!initialized || !enabled || !isServerJxacEnabled()) return;
    }
    
    const uint32_t now = (uint32_t)trap_Milliseconds();
    if (isModuleScanEnabled()) {
        processMemoryScan();
        // Wall-clock scheduling also works when game time pauses or wraps.
        if (!initialModuleScanDone || now - lastModuleScan >= JXAC_MODULE_SCAN_INTERVAL) {
            scanAndSendModules();
            lastModuleScan = now;
            initialModuleScanDone = qtrue;
        }
        // File hashing has its own per-frame limit; reliable send throttling
        // must not force a whole DLL to be read in one rendering frame.
        processModuleScan();
    } else {
        clearModuleQueue();
        clearMemoryScan();
        initialModuleScanDone = qfalse;
    }
    
    // Send periodic heartbeat
    if ( initialHeartbeatPending || cg.time < lastHeartbeat ||
         cg.time - lastHeartbeat > JXAC_HEARTBEAT_INTERVAL ) {
        sendHeartbeat();
        lastHeartbeat = cg.time;
        initialHeartbeatPending = qfalse;
    }
    
    // Renderer callbacks only record evidence. Send at most one violation from
    // a normal client frame, resetting the detector on every disable/re-enable.
    if ( isAntiTamperEnabled() ) {
        AntiTamper::init();
        AntiTamper::check();
    } else {
        AntiTamper::shutdown();
    }
    
    // One wall-clock budget for both bulk producers, independent of rendering
    // FPS or cg.time (which can pause/restart). No catch-up burst after a stall.
    // A confirmed cheat must not wait behind an entire screenshot upload.
    // Screenshots otherwise retain priority over status/module reports.
    while (CG_AutomaticCommandsReady() && bulkCommandBudget.take(now)) {
        if (isModuleScanEnabled() && processMemoryHitQueue()) {
            continue;
        } else if (screenshotTransferActive) {
            if (chunkQueueCount > 0) {
                ScreenshotChunk* chunk = &chunkQueue[chunkQueueHead];
                trap_SendClientCommand(va("jxac_ss_data %d %d %s",
                    chunk->chunkNum, chunk->bytesToSend, chunk->hexData));
                chunkQueueHead = (chunkQueueHead + 1) % MAX_CHUNK_QUEUE;
                --chunkQueueCount;
            } else {
                sendScreenshotComplete();
                screenshotTransferActive = screenshotPending = qfalse;
            }
        } else if (isModuleScanEnabled()) {
            if (!processMemoryQueue() && !processModuleQueue()) break;
        } else {
            break;
        }
    }
    
    // Check for screenshot timeout (if capture is pending but no data queued)
    if ( screenshotPending && !screenshotTransferActive && chunkQueueCount == 0 ) {
        if ( cg.time - screenshotRequestTime > JXAC_SCREENSHOT_TIMEOUT ) {
            // Timeout - clear pending state
            screenshotPending = qfalse;
        }
    }
}

///////////////////////////////////////////////////////////////////////////////

void Client::sendHeartbeat() {
    if ( !initialized || !enabled ) {
        return;
    }
    
    // Also check if server has JXAC enabled
    if ( !isServerJxacEnabled() ) {
        return;
    }
    
    // ET can discard text commands that arrive shortly after a HUD or chat
    // request. The binary heartbeat uses the existing JXAC message handler.
    // Leave any queued binary payload intact and keep the text fallback.
    if (trap_MessageStatus() == MESSAGE_EMPTY) {
        sendBinaryMessage(JXAC_MSG_HEARTBEAT, NULL, 0);
    }
    trap_SendClientCommand( va("jxac_heartbeat %s", JXAC_VERSION_STRING) );
}

///////////////////////////////////////////////////////////////////////////////

void Client::handleScreenshotRequest( int quality ) {
    if ( !initialized || !enabled ) {
        return;
    }
    
    if ( !isServerJxacEnabled() ) {
        return;
    }

#ifdef __ANDROID__
    // Android: Screenshots not supported - no working GL capture method
    CG_Printf("JXAC: Screenshots not supported on Android\n");
    return;
#endif
    
    if ( screenshotPending || screenshotCaptureDeferred ) {
        return;
    }
    
    screenshotPending = qtrue;
    screenshotRequestTime = cg.time;
    
    // Defer capture to frame() which runs on the GL thread
    deferredScreenshotQuality = quality;
    screenshotCaptureDeferred = qtrue;
}

///////////////////////////////////////////////////////////////////////////////

void Client::captureScreenshot( int quality ) {
    if ( !initialized || !enabled ) {
        return;
    }
    if (captureInProgress) {
        captureReentered = qtrue;
        return;
    }
    
    // Clamp quality
    if ( quality < JXAC_SS_QUALITY_MIN ) quality = JXAC_SS_QUALITY_MIN;
    if ( quality > JXAC_SS_QUALITY_MAX ) quality = JXAC_SS_QUALITY_MAX;
    
    screenshotQuality = quality;
    
    // Get GL config for screen dimensions
    glconfig_t glconfig;
    trap_GetGlconfig( &glconfig );
    
    int width = glconfig.vidWidth;
    int height = glconfig.vidHeight;
    
    // Allocate buffer for raw RGB framebuffer data
    int channels = 3;
    const size_t captureLimit = 64u * 1024u * 1024u;
    if (width <= 0 || height <= 0 ||
        static_cast<size_t>(width) > captureLimit / static_cast<size_t>(height) / channels) {
        screenshotPending = qfalse;
        return;
    }
    const size_t rowSize = static_cast<size_t>(width) * channels;
    const size_t bufferSize = rowSize * static_cast<size_t>(height);
    
    unsigned char* framebuffer = (unsigned char*)malloc( bufferSize );
    if ( !framebuffer ) {
        screenshotPending = qfalse;
        return;
    }

    // Initialize OpenGL if not already done
    if (!OpenGL::isInitialized()) {
        if (!OpenGL::init()) {
            free(framebuffer);
            screenshotPending = qfalse;
            return;
        }
    }
    
    captureInProgress = qtrue;
    captureReentered = qfalse;
    const bool captured = OpenGL::captureFramebuffer(0, 0, width, height, framebuffer);
    const bool interrupted = !captureInProgress || !initialized || !enabled || !isServerJxacEnabled();
    const bool reentered = captureReentered != qfalse;
    captureInProgress = captureReentered = qfalse;
    if (reentered) {
        free(framebuffer);
        screenshotPending = screenshotTransferActive = screenshotCaptureDeferred = qfalse;
        chunkQueueHead = chunkQueueTail = chunkQueueCount = 0;
        CG_Printf("JXAC: Screenshot discarded: game redrew during capture; image is unverified.\n");
        if (!interrupted) trap_SendClientCommand("jxac_ss_failed reentrant");
        return;
    }
    if (!captured || interrupted) {
        free(framebuffer);
        screenshotPending = qfalse;
        return;
    }
    
    // The framebuffer data is bottom-up (OpenGL convention), need to flip it
    unsigned char* flippedBuffer = (unsigned char*)malloc( bufferSize );
    if ( !flippedBuffer ) {
        free( framebuffer );
        screenshotPending = qfalse;
        return;
    }
    
    // Flip the image vertically (OpenGL stores bottom-to-top)
    for ( int y = 0; y < height; y++ ) {
        memcpy( flippedBuffer + static_cast<size_t>(y) * rowSize,
                framebuffer + static_cast<size_t>(height - 1 - y) * rowSize,
                rowSize );
    }
    
    free( framebuffer );
    
    // Compress to JPEG using stb_image_write
    int jpegSize = 0;
    unsigned char* jpegData = Screenshot::compressRawToJpeg( flippedBuffer, width, height, channels, quality, &jpegSize );
    
    free( flippedBuffer );
    
    if ( !jpegData || jpegSize <= 0 ) {
        screenshotPending = qfalse;
        return;
    }
    
    // Send the JPEG data to server
    sendScreenshotData( jpegData, jpegSize );
    
    free( jpegData );
}

///////////////////////////////////////////////////////////////////////////////

void Client::sendScreenshotData( const void* data, int size ) {
    if ( !initialized || !enabled ) {
        return;
    }
    
    // Try TCP first - it's more reliable for large data transfers
    if ( TcpClient::isReady() && !TcpClient::isTransferring() ) {
        // Store a copy of the data for TCP transfer
        // (TCP client needs the buffer to remain valid during async transfer)
        if (screenshotBuffer && screenshotBufferSize < size) {
            free(screenshotBuffer);
            screenshotBuffer = NULL;
            screenshotBufferSize = 0;
        }
        if (!screenshotBuffer) {
            screenshotBuffer = (unsigned char*)malloc(size);
        }
        if (screenshotBuffer) {
            memcpy(screenshotBuffer, data, size);
            screenshotBufferSize = size;
            
            if (TcpClient::sendScreenshot(screenshotBuffer, size, screenshotQuality)) {
                screenshotPending = qfalse;
                return;
            }
        }
    }
    
    // Fallback to UDP chunked transfer
    const unsigned char* bytes = (const unsigned char*)data;
    const int CHUNK_SIZE = XMOD_JXAC_COMMAND_CHUNK_BYTES;
    
    chunkQueueHead = 0;
    chunkQueueTail = 0;
    chunkQueueCount = 0;

    if (!data || size <= 0 || size > XMOD_JXAC_UDP_MAX_BYTES) {
        screenshotTransferActive = screenshotPending = qfalse;
        CG_Printf("JXAC: Screenshot exceeds UDP capacity; use TCP or a lower screenshot quality.\n");
        return;
    }
    
    int chunkNum = 0;
    int offset = 0;
    
    while ( offset < size ) {
        int bytesToSend = (size - offset > CHUNK_SIZE) ? CHUNK_SIZE : (size - offset);
        
        if ( chunkQueueCount >= MAX_CHUNK_QUEUE ) {
            chunkQueueHead = 0;
            chunkQueueTail = 0;
            chunkQueueCount = 0;
            screenshotTransferActive = qfalse;
            return;
        }
        
        ScreenshotChunk* chunk = &chunkQueue[chunkQueueTail];
        chunk->chunkNum = chunkNum;
        chunk->bytesToSend = bytesToSend;
        
        XmodJxacEncodeScreenshotChunk(bytes + offset, bytesToSend,
                                     chunk->hexData, sizeof(chunk->hexData));
        
        chunkQueueTail = (chunkQueueTail + 1) % MAX_CHUNK_QUEUE;
        chunkQueueCount++;
        
        offset += bytesToSend;
        chunkNum++;
    }
    
    screenshotTransferActive = qtrue;
}

///////////////////////////////////////////////////////////////////////////////

void Client::sendScreenshotComplete() {
    if ( !initialized || !enabled ) {
        return;
    }
    
    // Send screenshot complete message to server (silent)
    trap_SendClientCommand( "jxac_ss_complete" );
    // Silent - no console output
}

///////////////////////////////////////////////////////////////////////////////

void Client::handleCvarRequest( const char* cvarName ) {
    if ( !initialized || !enabled || !cvarName ) {
        return;
    }
    
    // Get CVAR value
    char value[256];
    trap_Cvar_VariableStringBuffer( cvarName, value, sizeof( value ) );
    
    // Send response to server
    sendCvarResponse( cvarName, value );
}

///////////////////////////////////////////////////////////////////////////////

void Client::sendCvarResponse( const char* cvarName, const char* value ) {
    if ( !initialized || !enabled || !cvarName || !value ) {
        return;
    }
    
    // Send CVAR value to server (silent)
    trap_SendClientCommand( va("jxac_cvar_resp %s %s", cvarName, value) );
    // Silent - no console output
}

///////////////////////////////////////////////////////////////////////////////

qboolean Client::isEnabled() {
    return (initialized && enabled) ? qtrue : qfalse;
}

///////////////////////////////////////////////////////////////////////////////

const char* Client::getVersion() {
    return JXAC_VERSION_STRING;
}

///////////////////////////////////////////////////////////////////////////////

void Client::compressScreenshot( const unsigned char* rawData, int width, int height, 
                                  int quality, unsigned char** outData, int* outSize ) {
    // This function is deprecated - use Screenshot::compressRawToJpeg instead
    // Kept for API compatibility
    *outData = NULL;
    *outSize = 0;
    
    if ( !rawData || !outData || !outSize ) {
        return;
    }
    
    int channels = 3;  // Assume RGB
    *outData = Screenshot::compressRawToJpeg( rawData, width, height, channels, quality, outSize );
}

///////////////////////////////////////////////////////////////////////////////

void Client::sendBinaryMessage( jxacMessageType_t type, const void* data, int dataLen ) {
    if ( !initialized || !enabled ) {
        return;
    }
    
    // Check if server has JXAC enabled
    if ( !cvars::bg_jxacEnabled.ivalue ) {
        return;
    }
    
    // Build binary message with header
    char msgBuf[MAX_BINARY_MESSAGE];
    jxacBinaryHeader_t* header = (jxacBinaryHeader_t*)msgBuf;
    
    // Validate data length fits (use size_t for consistent comparison)
    if ( (size_t)dataLen + sizeof(jxacBinaryHeader_t) > MAX_BINARY_MESSAGE ) {
        return;
    }
    
    header->magic = JXAC_BINARY_MAGIC;
    header->type = (unsigned short)type;
    header->dataLen = (unsigned short)dataLen;
    
    if ( data && dataLen > 0 ) {
        memcpy( msgBuf + sizeof(jxacBinaryHeader_t), data, dataLen );
    }
    
    // Send via binary message channel
    trap_SendMessage( msgBuf, sizeof(jxacBinaryHeader_t) + dataLen );
}

///////////////////////////////////////////////////////////////////////////////

void Client::handleBinaryMessage( const char* buf, int buflen ) {
    if ( !initialized || !enabled || !buf || buflen < (int)sizeof(jxacBinaryHeader_t) ) {
        return;
    }
    
    const jxacBinaryHeader_t* header = (const jxacBinaryHeader_t*)buf;
    
    // Validate magic
    if ( header->magic != JXAC_BINARY_MAGIC ) {
        return;
    }
    
    // Validate data length
    if ( header->dataLen + sizeof(jxacBinaryHeader_t) > (unsigned int)buflen ) {
        return;
    }
    
    const char* data = buf + sizeof(jxacBinaryHeader_t);
    
    switch ( header->type ) {
        case JXAC_MSG_SS_REQUEST:
            // Extract quality from data (4-byte int) using memcpy for alignment safety
            if ( header->dataLen >= 4 ) {
                int quality;
                memcpy( &quality, data, sizeof(quality) );
                handleScreenshotRequest( quality );
            }
            break;
            
        case JXAC_MSG_CVAR_REQUEST:
            // Extract CVAR name from data (null-terminated string)
            // Verify null terminator exists within bounds
            if ( header->dataLen > 0 ) {
                bool hasNull = false;
                for ( int i = 0; i < header->dataLen; i++ ) {
                    if ( data[i] == '\0' ) {
                        hasNull = true;
                        break;
                    }
                }
                if ( hasNull ) {
                    handleCvarRequest( data );
                }
            }
            break;
            
        case JXAC_MSG_STATUS:
            // Server status check - just acknowledge by updating heartbeat
            lastHeartbeat = cg.time;
            break;
            
        default:
            // Unknown message type - ignore
            break;
    }
}

///////////////////////////////////////////////////////////////////////////////

} // namespace jxac
