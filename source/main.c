#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <tex3ds.h>
#include <malloc.h>
#include <curl/curl.h>


#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define AVATAR_DOWNLOAD_MAX (512 * 1024)
#define AVATAR_TEXTURE_SIZE 128
#define LIST_AVATAR_TEXTURE_SIZE 32
#define TOP_W 400
#define SCREEN_H 240
#define BOTTOM_W 320
#define MENU_COUNT 9
#define MAX_VISIBLE 6
#define RESPONSE_SIZE 8192
#define INPUT_SIZE 256

#define REGISTER_URL "https://friendmii.cc/register3.php"
#define PROFILE_URL "https://friendmii.cc/profile3.php"
#define LOGIN_URL "https://friendmii.cc/login3.php"
#define MESSAGES_URL "https://friendmii.cc/messages3.php"
#define MAX_CONVERSATIONS 20
#define MAX_CHAT_MESSAGES 12
#define MAX_MATCH_PLAYERS 10
#define MATCH_FILTER_COUNT 6
#define LIKES_URL "https://friendmii.cc/likes3.php"
#define MATCHMAKING_URL "https://friendmii.cc/matchmaking3.php"
#define PLAYER_PROFILE_URL "https://friendmii.cc/player_profile3.php"
#define FRIENDS_URL "https://friendmii.cc/friends3.php"
#define SETTINGS_URL "https://friendmii.cc/settings3.php"
#define FORGOT_PASSWORD_URL "https://friendmii.cc/forgot_password3.php"

static const u32 BG = 0xFFF4F6F8;
static const u32 PANEL = 0xFFFFFFFF;
static const u32 PANEL2 = 0xFFE8EEF5;
static const u32 CYAN = 0xFF2563EB;
static const u32 WHITE = 0xFFFFFFFF;
static const u32 MUTED = 0xFF657084;
static const u32 GREEN = 0xFF16A34A;
static const u32 RED = 0xFFDC2626;
static const u32 PURPLE = 0xFF2563EB;
static const u32 PINK = 0xFF2563EB;
static const u32 YELLOW = 0xFFDBEAFE;
static const u32 BLUE = 0xFF93C5FD;

enum {
    MENU_HOME,
    MENU_PROFILE,
    MENU_MESSAGES,
    MENU_FIND,
    MENU_SETTINGS,
    MENU_LOGIN,
    MENU_REGISTER,
    MENU_LOGOUT,
    MENU_FORGOT_PASSWORD
};

static const char *menuItems[MENU_COUNT] = {
    "Home",
    "My Profile",
    "Messages",
    "Find Players",
    "Settings",
    "Login",
    "Register",
    "Logout",
    "Forgot Password"
};

static const char *descriptions[MENU_COUNT] = {
    "Welcome to Friendmii!",
    "Your Nintendo profile",
    "Your Friendmii conversations",
    "Find Nintendo players",
    "Customize your experience",
    "Connect to your account",
    "Create a Friendmii account",
    "Disconnect your account",
    "Change your password with mail"
};

static const u32 tileColors[6] = {
    0xFFDBEAFE,
    0xFFE8EEF5,
    0xFFDBEAFE,
    0xFFDCECE4,
    0xFFE8EEF5,
    0xFFDBEAFE
};

static C3D_RenderTarget *topTarget;
static C3D_RenderTarget *bottomTarget;
static C2D_TextBuf textBuffer;

static int selected = 0;
static int profilePage = 0; 
static int currentScreen = MENU_HOME;
static int visibleItems[MAX_VISIBLE];
static int visibleCount = 0;

static bool loggedIn = false;
static char sessionToken[129] = "";
static char currentUsername[INPUT_SIZE] = "";
static char statusMessage[256] = "Welcome to Friendmii!";
static u32 statusColor = GREEN;

static char responseBuffer[RESPONSE_SIZE];

static char profileBio[512] = "";
static char profileFavoriteGame[128] = "";
static char profileExperience[128] = "";
static char profileCodes[768] = "";
static int profileStars = 0;
static bool profileLoaded = false;

static char profileContinent[96] = "";
static char profileCountry[96] = "";
static char profileGender[48] = "";
static char profileBirthday[48] = "";
static char profileGameType[128] = "";
static char profileCreatedAt[64] = "";
static char profileAvatar[256] = "";
static char profileGames[256] = "";
static char profileMiiName[128] = "";
static char profileMiiImage[512] = "";
static char profileAvatarUrl[512] = "";

static char settingsCodeDS[96] = "";
static char settingsCodeWii[96] = "";
static char settingsCodeWiiU[96] = "";
static char settingsCode3DS[96] = "";
static char settingsCodeSwitch[96] = "";
static char settingsCodeSwitch2[96] = "";
static int settingsSelected = 0;
static int settingsScroll = 0;
#define SETTINGS_FIELD_COUNT 14

static C3D_Tex profileAvatarTexture;
static C2D_Image profileAvatarImage;
static Tex3DS_SubTexture profileAvatarSubTexture;
static bool profileAvatarTextureLoaded = false;
static int avatarTextureTargetSize = AVATAR_TEXTURE_SIZE;
static C2D_SpriteSheet settingsSheet = NULL;
static C2D_Image settingsImage;
static bool settingsLoaded = false;
static C2D_SpriteSheet homeSheet;
static C2D_Image homeIcon;
static bool homeIconLoaded = false;
static C2D_SpriteSheet LoginSheet;
static C2D_Image LoginIcon;
static bool LoginIconLoaded = false;
static C2D_SpriteSheet ForgotSheet;
static C2D_Image ForgotIcon;
static bool ForgotIconLoaded = false;


#define LIST_AVATAR_CACHE_SIZE 5
typedef struct {
    char url[256];
    C3D_Tex texture;
    C2D_Image image;
    Tex3DS_SubTexture subTexture;
    bool loaded;
} ListAvatarCacheEntry;
static ListAvatarCacheEntry listAvatarCache[LIST_AVATAR_CACHE_SIZE];
static void cacheListAvatar(int slot, const char *url);
static void preloadConversationAvatars(void);
static void preloadMatchAvatars(void);
static void unloadListAvatars(void);


typedef struct {
    int userId;
    char username[64];
    char lastMessage[128];
    char lastMessageAt[32];
    int unreadCount;
    char avatarUrl[256];
} Conversation;

typedef struct {
    long long id;
    int senderId;
    char message[256];
    char createdAt[32];
} ChatMessage;

static Conversation conversations[MAX_CONVERSATIONS];
static int conversationCount = 0;
static int conversationSelected = 0;
static int activeConversationUserId = 0;
static char activeConversationUsername[64] = "";
static char activeConversationAvatarUrl[256] = "";
static ChatMessage chatMessages[MAX_CHAT_MESSAGES];
static int chatMessageCount = 0;
static bool chatOpen = false;
static int chatMessageSelected = 0;

typedef struct {
    int userId;
    char username[64];
    char experience[64];
    char gameType[64];
    char country[64];
    char continent[32];
    char gender[32];
    char favoriteGame[64];
    char friendCode3ds[32];
    char friendStatus[32];
    char avatarUrl[256];
} MatchPlayer;
static MatchPlayer matchPlayers[MAX_MATCH_PLAYERS];
static int matchPlayerCount = 0;
static int matchPlayerSelected = 0;
static int matchFilterSelected = 0;
static bool matchDetailsOpen = false;
static int viewedProfilePage = 0;
static char viewedProfileUsername[64] = "";
static char viewedProfileBio[220] = "";
static char viewedProfileFavoriteGame[80] = "";
static char viewedProfileExperience[80] = "";
static char viewedProfileGameType[80] = "";
static char viewedProfileCountry[64] = "";
static char viewedProfileGender[40] = "";
static char viewedProfileBirthday[40] = "";
static char viewedProfile3dsCode[48] = "";
static char viewedProfileGames[180] = "";
static char matchFilterValues[MATCH_FILTER_COUNT][96] = {{0}};
static const char *matchFilterNames[MATCH_FILTER_COUNT] = {"Experience", "Game type pref", "Continent", "Gender", "Online", "Favorite game"};
static unsigned int onlineHeartbeatFrames = 0;
static int totalUnreadCount = 0;
static unsigned int messagePollFrames = 0;
static bool refreshUnreadCount(void);
static C2D_SpriteSheet faviconSheet = NULL;
static C2D_Image faviconImage;
static bool faviconLoaded = false;
static void drawFavicon(float x, float y, float scale);
static void drawBackground(void);
static C2D_SpriteSheet bgSheet;
static C2D_Image bgImage;
static bool bgLoaded = false;
static C2D_SpriteSheet messagesSheet = NULL;
static C2D_Image messagesImage;
static bool messagesLoaded = false;
static C2D_SpriteSheet findSheet = NULL;
static C2D_Image findImage;
static bool findLoaded = false;
static C2D_SpriteSheet ProfileSheet;
static C2D_Image ProfileIcon;
static bool ProfileIconLoaded = false;
static C2D_SpriteSheet PowerSheet;
static C2D_Image PowerIcon;
static bool PowerIconLoaded = false;
static C2D_SpriteSheet RegisterSheet;
static C2D_Image RegisterIcon;
static bool RegisterIconLoaded = false;
static int viewedProfileStars = 0;
static bool viewedProfileLiked = false;
static int viewedProfileUserId = 0;


static void setStatus(const char *message, u32 color)
{
    snprintf(statusMessage, sizeof(statusMessage), "%s", message);
    statusColor = color;
}

static void drawText(float x, float y, float size, u32 color, const char *text)
{
    C2D_Text textObject;
    C2D_TextBufClear(textBuffer);
    C2D_TextParse(&textObject, textBuffer, text ? text : "");
    C2D_TextOptimize(&textObject);

    float readableSize = size * 1.08f;
    C2D_DrawText(&textObject, 0, x, y, 0.5f, readableSize, readableSize, color);
}

static void loadSettingsIcon(void)
{
    settingsSheet = C2D_SpriteSheetLoad("romfs:/oip.t3x");

    if (settingsSheet)
    {
        settingsImage = C2D_SpriteSheetGetImage(settingsSheet, 0);
        settingsLoaded = (settingsImage.tex != NULL);
    }
    else
    {
        settingsLoaded = false;
    }
}



static void loadMessagesIcon(void)
{
    messagesSheet = C2D_SpriteSheetLoad("romfs:/messages.t3x");

    if (messagesSheet) {
        messagesImage = C2D_SpriteSheetGetImage(messagesSheet, 0);
        messagesLoaded = (messagesImage.tex != NULL);
    } else {
        messagesLoaded = false;
    }
}

static void loadFindIcon(void)
{
    findSheet = C2D_SpriteSheetLoad("romfs:/find.t3x");

    if (findSheet)
    {
        findImage = C2D_SpriteSheetGetImage(findSheet, 0);
        findLoaded = (findImage.tex != NULL);
    }
    else
    {
        findLoaded = false;
    }
}

static void loadBackground(void)
{
    bgSheet = C2D_SpriteSheetLoad("romfs:/bg.t3x");

    if (bgSheet) {
        bgImage = C2D_SpriteSheetGetImage(bgSheet, 0);
        bgLoaded = (bgImage.tex != NULL);
    } else {
        bgLoaded = false;
    }
}

static void drawRect(float x, float y, float w, float h, u32 color)
{
    C2D_DrawRectSolid(x, y, 0.5f, w, h, color);
}

static void drawCircle(float x, float y, float radius, u32 color)
{
    C2D_DrawCircle(
        x, y, 0.5f, radius,
        color, color, color, color
    );
}

static void drawRoundedTile(float x, float y, float w, float h, u32 color)
{
    drawRect(x + 7, y, w - 14, h, color);
    drawRect(x, y + 7, w, h - 14, color);
    drawCircle(x + 7, y + 7, 7, color);
    drawCircle(x + w - 7, y + 7, 7, color);
    drawCircle(x + 7, y + h - 7, 7, color);
    drawCircle(x + w - 7, y + h - 7, 7, color);
}


static void drawMiiAvatar(float cx, float cy, float r, u32 shirtColor, bool alternate)
{
    drawCircle(cx, cy, r, 0xFFFFFFFF);
    drawCircle(cx, cy, r - 2.0f, alternate ? 0xFFFFE0B7 : 0xFFFFDDBF);
  
    drawCircle(cx, cy - r * 0.28f, r * 0.66f, alternate ? 0xFF6D4C41 : 0xFF4B3B35);
    drawRect(cx - r * 0.60f, cy - r * 0.18f, r * 1.20f, r * 0.32f,
             alternate ? 0xFFFFE0B7 : 0xFFFFDDBF);

    drawCircle(cx - r * 0.28f, cy - r * 0.02f, r * 0.075f, 0xFF172033);
    drawCircle(cx + r * 0.28f, cy - r * 0.02f, r * 0.075f, 0xFF172033);
    drawRect(cx - r * 0.14f, cy + r * 0.25f, r * 0.28f, r * 0.045f, 0xFFCF7F82);
   
    drawCircle(cx, cy + r * 0.82f, r * 0.45f, shirtColor);
    drawRect(cx - r * 0.42f, cy + r * 0.70f, r * 0.84f, r * 0.22f, shirtColor);
}


static void drawMessagePreview(float x, float y, float scale, u32 color, const char *text, int maxChars)
{
    char line1[96] = "";
    char line2[96] = "";
    const char *src = text ? text : "";
    size_t len = strlen(src);
    if (len <= (size_t)maxChars) {
        snprintf(line1, sizeof(line1), "%s", src);
    } else {
        size_t split = (size_t)maxChars;
        while (split > 1 && src[split] != ' ' && src[split] != '\0') split--;
        if (split <= 1) split = (size_t)maxChars;
        snprintf(line1, sizeof(line1), "%.*s", (int)split, src);
        while (src[split] == ' ') split++;
        snprintf(line2, sizeof(line2), "%.90s", src + split);
        if (strlen(src + split) > 88) strcat(line2, "...");
    }
    drawText(x, y, scale, color, line1);
    if (line2[0]) drawText(x, y + 10.0f, scale, color, line2);
}


static void drawCloud(float x, float y, float scale)
{
    const u32 cloud = 0xFFFFFFFF;
    drawCircle(x, y, 7.0f * scale, cloud);
    drawCircle(x + 8.0f * scale, y - 4.0f * scale, 9.0f * scale, cloud);
    drawCircle(x + 18.0f * scale, y, 7.0f * scale, cloud);
    drawRect(x - 1.0f * scale, y, 20.0f * scale, 6.0f * scale, cloud);
}

static void drawFlower(float x, float y, u32 petalColor)
{
    drawCircle(x - 3, y, 2.4f, petalColor);
    drawCircle(x + 3, y, 2.4f, petalColor);
    drawCircle(x, y - 3, 2.4f, petalColor);
    drawCircle(x, y + 3, 2.4f, petalColor);
    drawCircle(x, y, 1.8f, 0xFF65C7E8);
}

static void rebuildVisibleItems(void)
{
    visibleCount = 0;

    if (loggedIn) {
        visibleItems[visibleCount++] = MENU_HOME;
        visibleItems[visibleCount++] = MENU_PROFILE;
        visibleItems[visibleCount++] = MENU_MESSAGES;
        visibleItems[visibleCount++] = MENU_FIND;
        visibleItems[visibleCount++] = MENU_SETTINGS;
        visibleItems[visibleCount++] = MENU_LOGOUT;
    } else {
        visibleItems[visibleCount++] = MENU_LOGIN;
        visibleItems[visibleCount++] = MENU_REGISTER;
        visibleItems[visibleCount++] = MENU_FORGOT_PASSWORD;
    }

    if (selected < 0)
        selected = 0;

    if (selected >= visibleCount)
        selected = visibleCount - 1;

    bool screenAvailable = false;

    for (int i = 0; i < visibleCount; i++) {
        if (visibleItems[i] == currentScreen) {
            screenAvailable = true;
            break;
        }
    }

    if (!screenAvailable)
        currentScreen = loggedIn ? MENU_HOME : MENU_LOGIN;
}

static int selectedVisiblePosition(void)
{
    for (int i = 0; i < visibleCount; i++) {
        if (visibleItems[i] == currentScreen)
            return i;
    }

    return selected;
}

static void drawIcon(int item, float cx, float cy)
{
    switch (item) {
        case MENU_HOME:
    if (homeIconLoaded) {
        C2D_DrawImageAt(
            homeIcon,
            cx - 16.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            1.0f,
            1.0f
        );
    }
    break;

        case MENU_PROFILE:
    if (ProfileIconLoaded) {
        C2D_DrawImageAt(
            ProfileIcon,
            cx - 24.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            66.0f / (float)ProfileIcon.tex->width,
            66.0f / (float)ProfileIcon.tex->height 
        );
    }
    break;

        
         case MENU_MESSAGES:
    if (messagesLoaded && messagesImage.tex)
    {
        C2D_DrawImageAt(
            messagesImage,
            cx - 30.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            56.0f / (float)messagesImage.tex->width,
            56.0f / (float)messagesImage.tex->height
        );
    }
    else
    {
       
        drawRoundedTile(cx - 16, cy - 13, 32, 23, WHITE);
        drawRect(cx - 8, cy + 8, 6, 5, WHITE);
        drawCircle(cx - 7, cy - 2, 2, tileColors[1]);
        drawCircle(cx, cy - 2, 2, tileColors[1]);
        drawCircle(cx + 7, cy - 2, 2, tileColors[1]);
    }
    break;

        
    case MENU_FIND:
    if (findLoaded && findImage.tex)
    {
        C2D_DrawImageAt(
            findImage,
            cx - 24.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            48.0f / (float)findImage.tex->width,
            48.0f / (float)findImage.tex->height
        );
    }

    drawText(
        cx - 25.0f,
        cy + 18.0f,
        0.30f,
        WHITE,
        ""
    );
    break;

        case MENU_SETTINGS:
    if (settingsLoaded && settingsImage.tex)
    {
        C2D_DrawImageAt(
            settingsImage,
            cx - 18.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            32.0f / (float)settingsImage.tex->width,
            32.0f / (float)settingsImage.tex->height
        );
    }
    else
    {
        
        drawCircle(cx, cy, 17, WHITE);
        drawCircle(cx, cy, 12, tileColors[1]);
    }
    break;
      

    case MENU_LOGIN:
    if (LoginIconLoaded) {
        C2D_DrawImageAt(
            LoginIcon,
            cx - 16.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            32.0f / (float)settingsImage.tex->width,
            32.0f / (float)settingsImage.tex->height
        );
    }
    break;

        case MENU_REGISTER:
    if (RegisterIconLoaded) {
        C2D_DrawImageAt(
            RegisterIcon,
            cx - 30.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            40.0f / (float)settingsImage.tex->width,
            40.0f / (float)settingsImage.tex->height
        );
    }
    break;

        case MENU_FORGOT_PASSWORD:
        if (ForgotIconLoaded) {
            C2D_DrawImageAt(
                ForgotIcon,
                cx - 16.0f,
                cy - 16.0f,
                0.5f,
                NULL,
                32.0f / (float)ForgotIcon.tex->width,
                32.0f / (float)ForgotIcon.tex->height
            );
        } else {
         
            drawCircle(cx, cy, 15, 0xFFDBEAFE);
            drawCircle(cx, cy, 5, 0xFF2563EB);
        }
        break;



        case MENU_LOGOUT:
    if (PowerIconLoaded) {
        C2D_DrawImageAt(
            PowerIcon,
            cx - 16.0f,
            cy - 16.0f,
            0.5f,
            NULL,
            32.0f / (float)settingsImage.tex->width,
            32.0f / (float)settingsImage.tex->height
        );
    }
    break;
    }
}

static void drawTile(int item, float x, float y, float w, float h, bool isSelected)
{
    u32 color = tileColors[item % 6];

    
    if (isSelected) {
        
        drawRoundedTile(x - 2, y - 2, w + 4, h + 4, 0xFFF97316); 
        
        
        drawRoundedTile(x, y, w, h, 0xFFFDE6D2);
    } else {
        
        drawRoundedTile(x, y, w, h, color);
    }

    
    if (item == MENU_MESSAGES && totalUnreadCount > 0) {
        char unreadText[12];
        if (totalUnreadCount > 99) snprintf(unreadText, sizeof(unreadText), "99+");
        else snprintf(unreadText, sizeof(unreadText), "%d", totalUnreadCount);

        float badgeX = x + w - 9.0f;
        float badgeY = y + 10.0f;
        drawCircle(badgeX, badgeY, 10.0f, 0xFFDC2626);
        drawText(badgeX - (totalUnreadCount >= 10 ? 7.0f : 3.5f),
                 badgeY - 5.0f, 0.22f, WHITE, unreadText);
    }

    
    drawIcon(item, x + w / 2, y + 22);

  
    C2D_Text textObj;
    float textWidth = 0.0f;
    float textHeight = 0.0f;
    float scale = 0.39f * 1.08f; 

    C2D_TextBufClear(textBuffer);
    C2D_TextParse(&textObj, textBuffer, menuItems[item]);
    C2D_TextGetDimensions(&textObj, scale, scale, &textWidth, &textHeight);

    float textX = x + (w - textWidth) / 2.0f; 
    float textY = y + h - 18.0f;              

    C2D_DrawText(&textObj, 0, textX, textY, 0.5f, scale, scale, 0xFF172033);

    
}
static void drawTop(void)
{
    C2D_TargetClear(topTarget, 0xFFF4F6F8);
    C2D_SceneBegin(topTarget);
    drawBackground();

    if (currentScreen == MENU_MESSAGES) {
        drawRect(0, 0, 400, 240, 0xFFF4F6F8);
        drawRoundedTile(9, 9, 382, 43, 0xFFE8EEF5);
        drawRoundedTile(9, 7, 382, 43, 0xFFFFFFFF);
        
        if (chatOpen) {
            
            if (listAvatarCache[0].loaded) {
                C2D_DrawImageAt(listAvatarCache[0].image, 15.0f, 12.0f, 0.5f, NULL, 
                                32.0f / (float)LIST_AVATAR_TEXTURE_SIZE, 
                                32.0f / (float)LIST_AVATAR_TEXTURE_SIZE);
            } else {
                drawMiiAvatar(31, 28, 16, 0xFF2563EB, true);
            }
            drawText(55, 15, 0.48f, 0xFF172033, activeConversationUsername);
            drawText(55, 32, 0.24f, 0xFF657084, "Friendmii messages");
            drawCircle(370, 28, 5, 0xFF16A34A);
        } else {
             if (messagesLoaded && messagesImage.tex)
            {
                
                C2D_DrawImageAt(
                    messagesImage,
                    18.0f, 
                    14.0f,
                    0.5f,
                    NULL,
                    32.0f / (float)messagesImage.tex->width, 
                    32.0f / (float)messagesImage.tex->height
                );
            }
            else
            {
                
                drawCircle(29, 28, 13, 0xFF2563EB);
                drawCircle(29, 28, 8, 0xFFDBEAFE);
            }
            
            drawText(56, 14, 0.52f, 0xFF172033, "Messages");
            drawText(51, 32, 0.24f, 0xFF657084, "Your Nintendo friends");
            char countText[48];
            snprintf(countText, sizeof(countText), "%d chats", conversationCount);
            drawText(333, 22, 0.25f, 0xFF2563EB, countText);
        }

        if (!loggedIn) {
            drawRoundedTile(22, 75, 356, 92, 0xFFFFFFFF);
            drawMiiAvatar(68, 118, 25, 0xFF2563EB, false);
            drawText(108, 99, 0.42f, 0xFF172033, "Sign in to your account");
            drawText(108, 123, 0.29f, 0xFF657084, "Log in to chat with your friends.");
        } else if (!chatOpen) {
         
            if (conversationCount == 0) {
                drawRoundedTile(22, 77, 356, 88, 0xFFFFFFFF);
                drawMiiAvatar(67, 120, 24, 0xFF2563EB, false);
                drawText(105, 99, 0.39f, 0xFF172033, "No conversations yet");
                drawText(105, 122, 0.27f, 0xFF657084, "When someone messages you, it appears here.");
            }
            for (int i = 0; i < conversationCount && i < 5; i++) {
                float y = 61.0f + i * 34.0f;
                if (i == conversationSelected){
                    drawRoundedTile(13, y, 374, 31, 0xFFE8EEF5);
                    drawRoundedTile(16, y + 1, 368, 30, 0xFFE2E8F0);
                    drawRoundedTile(15, y - 1, 370, 30, i == conversationSelected ? 0xFFFFFFFF : 0xFFFFFFFF);
                
                }if ((i < LIST_AVATAR_CACHE_SIZE) && listAvatarCache[i].loaded){
                    C2D_DrawImageAt(listAvatarCache[i].image, 23.0f, y + 3.0f, 0.5f, NULL, 22.0f / (float)LIST_AVATAR_TEXTURE_SIZE, 22.0f / (float)LIST_AVATAR_TEXTURE_SIZE);
                } else {
                    drawMiiAvatar(34, y + 14, 11, tileColors[i % 6], (i % 2) != 0);
                }
                drawText(52, y + 4, 0.31f, 0xFF172033, conversations[i].username);
                drawMessagePreview(52, y + 17, 0.20f, 0xFF657084, conversations[i].lastMessage, 47);
                if (conversations[i].unreadCount > 0) {
                    drawCircle(367, y + 14, 8, 0xFF2563EB);
                    char unread[12]; snprintf(unread, sizeof(unread), "%d", conversations[i].unreadCount);
                    drawText(362, y + 10, 0.20f, 0xFFFFFFFF, unread);
                }
            }
        } else {
        
            int first = chatMessageCount > 5 ? chatMessageCount - 5 : 0;
            if (chatMessageCount == 0)
                drawText(124, 111, 0.32f, 0xFF657084, "Say hello to your new friend!");
            
            for (int j = first; j < chatMessageCount; j++) {
                int visibleIndex = j - first;
                float y = 60.0f + visibleIndex * 32.0f;
                bool incoming = chatMessages[j].senderId == activeConversationUserId;
                float bubbleX = incoming ? 49.0f : 151.0f;
                float bubbleW = incoming ? 286.0f : 200.0f;
                
                if (incoming) {
                
                    if (listAvatarCache[0].loaded) {
                        C2D_DrawImageAt(listAvatarCache[0].image,
                                        18.0f, y + 2.0f, 0.5f, NULL,
                                        22.0f / (float)LIST_AVATAR_TEXTURE_SIZE,
                                        22.0f / (float)LIST_AVATAR_TEXTURE_SIZE);
                    } else {
                        drawMiiAvatar(29, y + 13, 11, 0xFFBFDBFE, true);
                    }
                }
                
                if (j == chatMessageSelected) drawRoundedTile(bubbleX - 2, y - 2, bubbleW + 4, 31, 0xFF93C5FD);
                drawRoundedTile(bubbleX, y, bubbleW, 27, incoming ? 0xFFFFFFFF : 0xFFDCCAFF);
                drawText(bubbleX + 8, y + 3, 0.19f, 0xFF657084,
                         incoming ? activeConversationUsername : "You");
                char bubbleText[64];
                snprintf(bubbleText, sizeof(bubbleText), "%.*s",
                         incoming ? 43 : 29, chatMessages[j].message);
                drawText(bubbleX + 8, y + 14, 0.23f, 0xFF172033, bubbleText);
            }
        }
        drawRect(0, 231, 400, 9, 0xFFE3D8FF);
        drawText(12, 231, 0.20f, 0xFF657084,
                 chatOpen ? "FRIENDMII  /  DIRECT MESSAGES" : "FRIENDMII  /  CONVERSATIONS");
        C2D_Flush();
        return;
    }

    drawRect(0, 0, 400, 240, 0xFFF4F6F8);
    drawRect(0, 0, 400, 4, 0xFF2563EB);
    drawRect(0, 211, 400, 29, 0xFFE8EEF5);

    drawRoundedTile(12, 8, 376, 37, 0xFFFFFFFF);
    drawRect(12, 8, 4, 37, 0xFF2563EB);


        drawFavicon(20.0f, 12.0f, 0.12f); 


        drawText(65, 17, 0.55f, 0xFF172033, "Friendmii");


        drawText(65, 30, 0.22f, 0xFF657084, "The house of Matchmaking players.");

    if (loggedIn) {
        drawRoundedTile(284, 14, 93, 21, 0xFFE8EEF5);
        drawCircle(294, 24, 3, 0xFF16A34A);
        drawText(301, 18, 0.29f, 0xFF172033, currentUsername);

        for (int i = 0; i < visibleCount; i++) {
            int item = visibleItems[i];
            if (item == MENU_LOGOUT) continue;
            float x = 17.0f + (i % 3) * 125.0f;
            float y = 53.0f + (i / 3) * 78.0f;
            drawTile(item, x, y, 115, 68, item == currentScreen);
        }
        drawTile(MENU_LOGOUT, 267, 133, 115, 68, currentScreen == MENU_LOGOUT);
    } else {
        drawText(82, 62, 0.43f, 0xFF172033, "Welcome to Friendmii!");
        drawText(69, 77, 0.32f, 0xFF657084, "Meet players with your style, add friend codes and have fun !");
        
    
        drawTile(MENU_LOGIN, 25, 105, 106, 78, currentScreen == MENU_LOGIN);
        drawTile(MENU_REGISTER, 147, 105, 106, 78, currentScreen == MENU_REGISTER);
        drawTile(MENU_FORGOT_PASSWORD, 269, 105, 106, 78, currentScreen == MENU_FORGOT_PASSWORD);
        
        drawText(60, 200, 0.30f, 0xFF475569, "All Your Nintendo friends in one place !");
    }

    C2D_Flush();
}

static void drawBottom(void)
{
    C2D_TargetClear(bottomTarget, 0xFFF4F6F8);
    C2D_SceneBegin(bottomTarget);
    drawBackground();
    drawRect(0, 0, 320, 4, 0xFF2563EB);

    

    switch (currentScreen)
    {
        case MENU_HOME:
        {
            drawRoundedTile(12, 50, 296, 91, 0xFF2563EB);
            drawRoundedTile(12, 47, 296, 91, 0xFFFFFFFF);
            drawCircle(45, 82, 19, 0xFFDBEAFE);
            drawCircle(45, 76, 6, 0xFFFFFFFF);
            C2D_DrawEllipse(45, 91, 0.5f, 11.0f, 7.0f,
                            0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF);
            drawText(73, 59, 0.44f, 0xFF172033,
                     loggedIn ? "Welcome back!" : "Welcome to Friendmii!");
            drawText(73, 80, 0.32f, 0xFF657084,
                     "Have fun !.");
            drawText(73, 98, 0.32f, 0xFF657084,
                     "Discover players and share codes with your friends !.");

            drawRoundedTile(12, 146, 296, 43, 0xFFE8EEF5);
            drawCircle(30, 166, 8, 0xFF16A34A);
            drawCircle(30, 166, 4, 0xFFFFFFFF);
            drawText(45, 154, 0.36f, 0xFF172033,
                     loggedIn ? currentUsername : "Guest Mii");
            drawText(45, 171, 0.29f, 0xFF475569,
                     loggedIn ? "Ready to play!" : "Log in to join the plaza.");
            break;
        }

        case MENU_PROFILE:
        {
            drawRoundedTile(12, 50, 296, 145, 0xFF2563EB);
            drawRoundedTile(12, 47, 296, 145, 0xFFFFFFFF);
            if (!loggedIn) {
                drawText(22, 65, 0.42f, 0xFFDC2626, "You are not logged in.");
                drawText(22, 87, 0.31f, 0xFF657084, "Open Login to access your profile.");
            } else if (!profileLoaded) {
                drawText(22, 65, 0.42f, 0xFF172033, "Your Mii profile");
                drawText(22, 87, 0.31f, 0xFF657084, "Press A to load your profile.");
            } else {
                
                drawCircle(39, 73, 22, 0xFFDBEAFE);
                drawCircle(39, 73, 18, 0xFFFFFFFF);
                if (profileAvatarTextureLoaded) {
                    C2D_DrawImageAt(profileAvatarImage, 22.0f, 56.0f, 0.5f,
                                    NULL, 34.0f / (float)AVATAR_TEXTURE_SIZE,
                                    34.0f / (float)AVATAR_TEXTURE_SIZE);
                } else {
                    drawCircle(39, 68, 5, 0xFF2563EB);
                    C2D_DrawEllipse(39, 80, 0.5f, 8.0f, 5.0f,
                                    0xFF2563EB, 0xFF2563EB, 0xFF2563EB, 0xFF2563EB);
                }
                drawText(68, 57, 0.40f, 0xFF172033, currentUsername);
                char starsText[48];
                snprintf(starsText, sizeof(starsText), "Stars: %d", profileStars);
                drawText(68, 76, 0.30f, 0xFF2563EB, starsText);
                drawRect(20, 101, 280, 1, 0xFFE8E2EF);

                if (profilePage == 0) {
                    drawText(20, 105, 0.27f, 0xFF657084,
                             profileBio[0] ? profileBio : "No bio set.");
                    drawText(20, 121, 0.30f, 0xFF2563EB, "FRIEND CODES");
                    if (profileCodes[0]) {
                        char codesCopy[sizeof(profileCodes)];
                        snprintf(codesCopy, sizeof(codesCopy), "%s", profileCodes);
                        char *line = strtok(codesCopy, "\n");
                        float codeY = 131.0f;
                        int shown = 0;
                        while (line && shown < 6) {
                            drawText(22, codeY, 0.22f, 0xFF172033, line);
                            codeY += 9.0f;
                            shown++;
                            line = strtok(NULL, "\n");
                        }
                        if (line)
                            drawText(22, 187, 0.18f, 0xFF657084, "More codes: friendmii.cc");
                    } else {
                        drawText(22, 138, 0.26f, 0xFF657084, "No friend code available");
                    }
                } else if (profilePage == 1) {
                    drawText(20, 105, 0.30f, 0xFF2563EB, "PERSONAL INFORMATION");
                    char line[192];
                    snprintf(line, sizeof(line), "Continent: %s",
                             profileContinent[0] ? profileContinent : "Not specified");
                    drawText(20, 120, 0.27f, 0xFF172033, line);
                    snprintf(line, sizeof(line), "Country: %s",
                             profileCountry[0] ? profileCountry : "Not specified");
                    drawText(20, 133, 0.27f, 0xFF172033, line);
                    snprintf(line, sizeof(line), "Gender: %s",
                             profileGender[0] ? profileGender : "Not specified");
                    drawText(20, 146, 0.27f, 0xFF172033, line);
                    snprintf(line, sizeof(line), "Birthday: %s",
                             profileBirthday[0] ? profileBirthday : "Not specified");
                    drawText(20, 159, 0.27f, 0xFF172033, line);
                    drawText(20, 176, 0.22f, 0xFF657084,
                             "Use LEFT/RIGHT to change profile page.");
                } else {
                    drawText(20, 105, 0.30f, 0xFF2563EB, "GAMES & ACCOUNT");
                    char line[192];
                    snprintf(line, sizeof(line), "Experience: %s",
                             profileExperience[0] ? profileExperience : "Not specified");
                    drawText(20, 120, 0.25f, 0xFF172033, line);
                    snprintf(line, sizeof(line), "Game types: %s",
                             profileGameType[0] ? profileGameType : "Not specified");
                    drawText(20, 134, 0.25f, 0xFF172033, line);
                    snprintf(line, sizeof(line), "Favorite: %s",
                             profileFavoriteGame[0] ? profileFavoriteGame : "Not specified");
                    drawText(20, 148, 0.25f, 0xFF172033, line);
                    snprintf(line, sizeof(line), "Member since: %s",
                             profileCreatedAt[0] ? profileCreatedAt : "Not specified");
                    drawText(20, 162, 0.23f, 0xFF172033, line);
                    if (profileMiiName[0]) {
                        snprintf(line, sizeof(line), "Mii: %s", profileMiiName);
                        drawText(20, 176, 0.23f, 0xFF657084, line);
                    } else {
                        drawText(20, 176, 0.22f, 0xFF657084,
                                 "Use LEFT/RIGHT to change profile page.");
                    }
                }
            }
          
            if (loggedIn && profileLoaded) {
                const char *pageNames[3] = {"1/3  Codes", "2/3  Personal", "3/3  Games"};
                drawText(205, 183, 0.20f, 0xFF657084, pageNames[profilePage]);
            }
            break;
        }

        case MENU_MESSAGES:
{
    drawRoundedTile(12, 50, 296, 49, 0xFF2563EB);
    drawRoundedTile(12, 47, 296, 49, 0xFFFFFFFF);

    if (messagesLoaded && messagesImage.tex)
    {
        C2D_DrawImageAt(
            messagesImage,
            20.0f, 56.0f, 0.5f,
            NULL,
            28.0f / messagesImage.tex->width,
            28.0f / messagesImage.tex->height
        );
    }

    drawText(
        56, 58, 0.39f, 0xFF172033,
        chatOpen ? "Reply to your friend" : "Your conversations"
    );

    drawText(
        56, 77, 0.25f, 0xFF657084,
        chatOpen ? "UP/DOWN select a message, L/R change edit delete message"
                 : "D-PAD UP/DOWN selects a chat"
    );

    
    break;
}

        case MENU_FIND:
        {
            
            drawRoundedTile(12, 47, 296, 150, 0xFFFFFFFF);
            drawRect(12, 47, 4, 150, 0xFF2563EB);
            drawText(24, 55, 0.43f, 0xFF172033,
                     "Find players");
            drawRect(24, 77, 272, 1, 0xFFE2E8F0);

            if (!loggedIn) {
                drawText(24, 101, 0.31f, 0xFF657084, "Log in to discover players.");
            } else if (matchDetailsOpen && matchPlayerCount > 0 && matchPlayerSelected < matchPlayerCount) {
                char line[150];
                drawText(24, 80, 0.38f, 0xFF172033,
                         viewedProfileUsername[0] ? viewedProfileUsername : matchPlayers[matchPlayerSelected].username);
                char starsLine[64];

            snprintf(
            starsLine, sizeof(starsLine),
            "Stars: %d  %s",
            viewedProfileStars,
            viewedProfileLiked ? "Starred" : "Star"
            );

drawText(24, 96, 0.23f, 0xFF2563EB, starsLine);
                drawCircle(278, 96, 17, 0xFFE8EEF5);
                if (profileAvatarTextureLoaded) {
                    C2D_DrawImageAt(profileAvatarImage, 261.0f, 79.0f, 0.5f,
                                    NULL, 34.0f / (float)AVATAR_TEXTURE_SIZE,
                                    34.0f / (float)AVATAR_TEXTURE_SIZE);
                }
                if (viewedProfilePage == 0) {
                    snprintf(line, sizeof(line), "Bio: %.92s", viewedProfileBio[0] ? viewedProfileBio : "No bio set");
                    drawText(24, 109, 0.25f, 0xFF657084, line);
                    snprintf(line, sizeof(line), "Favorite: %.92s", viewedProfileFavoriteGame[0] ? viewedProfileFavoriteGame : "Not set");
                    drawText(24, 127, 0.25f, 0xFF657084, line);
                    snprintf(line, sizeof(line), "Experience: %.92s", viewedProfileExperience[0] ? viewedProfileExperience : "Not set");
                    drawText(24, 145, 0.25f, 0xFF657084, line);
                    snprintf(line, sizeof(line), "Game type: %.92s", viewedProfileGameType[0] ? viewedProfileGameType : "Not set");
                    drawText(24, 163, 0.25f, 0xFF657084, line);
                } else {
                    snprintf(line, sizeof(line), "Country: %.92s", viewedProfileCountry[0] ? viewedProfileCountry : "Not set");
                    drawText(24, 109, 0.25f, 0xFF657084, line);
                    snprintf(line, sizeof(line), "Gender: %.92s", viewedProfileGender[0] ? viewedProfileGender : "Not set");
                    drawText(24, 127, 0.25f, 0xFF657084, line);
                    snprintf(line, sizeof(line), "Birthday: %.92s", viewedProfileBirthday[0] ? viewedProfileBirthday : "Not set");
                    drawText(24, 145, 0.25f, 0xFF657084, line);
                    snprintf(line, sizeof(line), "3DS: %.92s", viewedProfile3dsCode[0] ? viewedProfile3dsCode : matchPlayers[matchPlayerSelected].friendCode3ds);
                    drawText(24, 163, 0.25f, 0xFF172033, line);
                    if (viewedProfileGames[0]) {
                        snprintf(line, sizeof(line), "Games: %.92s", viewedProfileGames);
                        drawText(24, 173, 0.22f, 0xFF657084, line);
                    }
                }
            } else if (matchPlayerCount == 0) {
                drawText(24, 101, 0.33f, 0xFF657084,
                         "No players found.");
                drawText(24, 121, 0.25f, 0xFF657084,
                         "Press Y to search again.");
            } else {
                char filterLine[100];
                snprintf(filterLine, sizeof(filterLine), "Filter: %s / %s",
                         matchFilterNames[matchFilterSelected],
                         matchFilterValues[matchFilterSelected][0] ? matchFilterValues[matchFilterSelected] : "All");
                drawText(24, 81, 0.23f, 0xFF657084, filterLine);
                int first = matchPlayerSelected > 3 ? matchPlayerSelected - 3 : 0;
                for (int i = first; i < matchPlayerCount && i < first + 5; i++) {
                    float y = 101.0f + (float)(i - first) * 17.0f;
                    if (i == matchPlayerSelected)
                        drawRoundedTile(21, y - 3, 278, 17, 0xFFE8EEF5);
                    int avatarSlot = i - first;
                    if (avatarSlot >= 0 && avatarSlot < LIST_AVATAR_CACHE_SIZE &&
                        listAvatarCache[avatarSlot].loaded && matchPlayers[i].avatarUrl[0] &&
                        strcmp(listAvatarCache[avatarSlot].url, matchPlayers[i].avatarUrl) == 0) {
                    } else {
                    }
                    drawText(49, y, 0.30f, 0xFF172033, matchPlayers[i].username);
                    char friendCodeLabel[40];
                    if (matchPlayers[i].friendCode3ds[0])
                        snprintf(friendCodeLabel, sizeof(friendCodeLabel), "%.18s", matchPlayers[i].friendCode3ds);
                    else
                        snprintf(friendCodeLabel, sizeof(friendCodeLabel), "No 3DS code");
                    drawText(202, y, 0.20f, 0xFF657084, friendCodeLabel);
                }
            }

            drawRect(24, 181, 272, 1, 0xFFE8E2EF);
            if (matchDetailsOpen) {
            } else {
            }
            drawText(24, 211, 0.22f, 0xFF2563EB,
                     matchDetailsOpen ? "B back to players" :
                     "L/R filter   SELECT edit filters");
            break;
        }

                case MENU_SETTINGS:
        {
            drawRoundedTile(12, 47, 296, 151, 0xFFFFFFFF);
            drawRect(12, 47, 4, 151, 0xFF2563EB);
            
        
            drawText(23, 53, 0.38f, 0xFF172033, "Edit your Friendmii profile");
            
          
            drawText(23, 67, 0.21f, 0xFF2563EB, "To change your avatar, go to:");
            drawText(23, 77, 0.21f, 0xFF2563EB, "friendmii.cc on your PC/Phone");
        
            
            if (!loggedIn) {
                drawText(24, 115, 0.31f, 0xFFDC2626, "Please log in first.");
            } else if (!settingsLoaded) {
                drawText(24, 115, 0.28f, 0xFF657084, "Press Y to load settings.");
            } else {
                const char *labels[SETTINGS_FIELD_COUNT] = {
                    "Username", "Birthday", "Bio", "Continent", "Gender",
                    "Favorite game type", "Favorite game", "Experience",
                    "DS friend code", "Wii friend code", "Wii U friend code",
                    "3DS friend code", "Switch friend code", "Switch 2 friend code"
                };
                const char *values[SETTINGS_FIELD_COUNT] = {
                    currentUsername, profileBirthday, profileBio, profileContinent,
                    profileGender, profileGameType, profileFavoriteGame, profileExperience,
                    settingsCodeDS, settingsCodeWii, settingsCodeWiiU,
                    settingsCode3DS, settingsCodeSwitch, settingsCodeSwitch2
                };
                int first = settingsScroll;
                for (int row = 0; row < 7 && first + row < SETTINGS_FIELD_COUNT; row++) {
                    int idx = first + row;
                    
                    float y = 101.0f + row * 14.0f;
                    if (idx == settingsSelected)
                        drawRoundedTile(19, y - 2, 282, 14, 0xFFDBEAFE);
                    drawText(24, y, 0.22f, idx == settingsSelected ? 0xFF1D4ED8 : 0xFF475569, labels[idx]);
                    char shown[64];
                    snprintf(shown, sizeof(shown), "%.29s", values[idx][0] ? values[idx] : "(empty)");
                    drawText(161, y, 0.21f, 0xFF172033, shown);
                }
            }


            break;
        }

        case MENU_LOGIN:
        {
            drawRoundedTile(12, 50, 296, 140, 0xFF2563EB);
            drawRoundedTile(12, 47, 296, 140, 0xFFFFFFFF);
            drawText(22, 78, 0.50f, 0xFF172033, "Login");
            drawText(22, 101, 0.32f, 0xFF657084, "Sign in to your Friendmii account !");
            drawText(22, 122, 0.32f, 0xFF657084, "You can sign in with your email or username !");
            break;
        }

        case MENU_REGISTER:
        {
            drawRoundedTile(12, 50, 296, 140, 0xFF2563EB);
            drawRoundedTile(12, 47, 296, 140, 0xFFFFFFFF);
            drawCircle(40, 78, 13, 0xFFDBEAFE);
            drawText(62, 60, 0.43f, 0xFF172033, "Create Account");
            drawText(22, 101, 0.32f, 0xFF657084, "Join the Friendmii community.");
            drawText(22, 122, 0.32f, 0xFF657084, "Follow the prompts on screen.");
            break;
        }

        case MENU_FORGOT_PASSWORD:
    {
        drawRoundedTile(12, 50, 296, 140, 0xFF2563EB);
        drawRoundedTile(12, 47, 296, 140, 0xFFFFFFFF);

        drawCircle(40, 78, 13, 0xFFDBEAFE);
        drawText(62, 60, 0.43f, 0xFF172033,
             "Forgot password?");

        drawText(22, 101, 0.30f, 0xFF657084,
             "Forgot your Friendmii password?");

        drawText(22, 122, 0.28f, 0xFF657084,
             "Select this option to reset it by email.");

        break;
}

        case MENU_LOGOUT:
        {
            drawRoundedTile(12, 50, 296, 140, 0xFF2563EB);
            drawRoundedTile(12, 47, 296, 140, 0xFFFFFFFF);
            drawText(22, 60, 0.43f, 0xFF172033, "Logout");
            drawRect(22, 80, 276, 1, 0xFFE8E2EF);
            drawText(22, 98, 0.32f, 0xFF657084,
                     loggedIn ? "Select this option to log out." : "Already logged out.");
            break;
        }
        default:
            break;
    }

   
    drawRoundedTile(12, 200, 296, 25, 0xFF2563EB);
    drawRoundedTile(12, 197, 296, 25, 0xFFFFFFFF);
    drawCircle(24, 209, 4, statusColor);
    drawText(34, 204, 0.27f, 0xFF172033, statusMessage);
    drawFlower(300, 231, 0xFF93C5FD);
    C2D_Flush();
}

static bool askText(const char *hint, const char *initial, char *output, size_t outputSize)
{
    if (!output || outputSize == 0)
        return false;

    SwkbdState keyboard;
    swkbdInit(&keyboard, SWKBD_TYPE_NORMAL, 2, -1);
    swkbdSetHintText(&keyboard, hint);
    swkbdSetButton(&keyboard, SWKBD_BUTTON_LEFT, "Cancel", false);
    swkbdSetButton(&keyboard, SWKBD_BUTTON_RIGHT, "OK", true);
    swkbdSetInitialText(&keyboard, initial ? initial : "");

    char input[INPUT_SIZE];
    memset(input, 0, sizeof(input));

    SwkbdButton button = swkbdInputText(&keyboard, input, sizeof(input));

    if (button != SWKBD_BUTTON_RIGHT || input[0] == '\0')
        return false;

    snprintf(output, outputSize, "%s", input);
    return true;
}

static bool askTextAllowEmpty(const char *hint, const char *initial, char *output, size_t outputSize)
{
    if (!output || outputSize == 0 || outputSize > INPUT_SIZE)
        return false;
    SwkbdState keyboard;
    swkbdInit(&keyboard, SWKBD_TYPE_NORMAL, 2, -1);
    swkbdSetHintText(&keyboard, hint);
    swkbdSetButton(&keyboard, SWKBD_BUTTON_LEFT, "Cancel", false);
    swkbdSetButton(&keyboard, SWKBD_BUTTON_RIGHT, "OK", true);
    swkbdSetInitialText(&keyboard, initial ? initial : "");
    char input[INPUT_SIZE];
    memset(input, 0, sizeof(input));
    SwkbdButton button = swkbdInputText(&keyboard, input, sizeof(input));
    if (button != SWKBD_BUTTON_RIGHT)
        return false;
    if (strcmp(input, "CLEAR") == 0 || strcmp(input, "clear") == 0)
        input[0] = '\0';
    snprintf(output, outputSize, "%s", input);
    return true;
}

static bool jsonEscape(const char *input, char *output, size_t outputSize)
{
    if (!input || !output || outputSize == 0)
        return false;

    size_t j = 0;

    for (size_t i = 0; input[i] != '\0'; i++) {
        unsigned char c = (unsigned char)input[i];

        if (c == '"' || c == '\\') {
            if (j + 2 >= outputSize)
                return false;

            output[j++] = '\\';
            output[j++] = (char)c;
        } else if (c < 0x20) {
            if (j + 1 >= outputSize)
                return false;

            output[j++] = ' ';
        } else {
            if (j + 1 >= outputSize)
                return false;

            output[j++] = (char)c;
        }
    }

    output[j] = '\0';
    return true;
}

static bool jsonGetString(const char *json, const char *key, char *output, size_t outputSize)
{
    if (!json || !key || !output || outputSize == 0)
        return false;

    char searchKey[128];

    snprintf(searchKey, sizeof(searchKey), "\"%s\"", key);

    const char *p = strstr(json, searchKey);

    if (!p)
        return false;

    p = strchr(p + strlen(searchKey), ':');

    if (!p)
        return false;

    p++;

    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;

    if (*p != '"')
        return false;

    p++;

    size_t j = 0;

    while (*p && *p != '"') {
        if (*p == '\\' && p[1] != '\0') {
            p++;
            if (j + 1 >= outputSize)
                return false;

            if (*p == 'n')
                output[j++] = '\n';
            else if (*p == 'r')
                output[j++] = '\r';
            else if (*p == 't')
                output[j++] = '\t';
            else
                output[j++] = *p;

            p++;
        } else {
            if (j + 1 >= outputSize)
                return false;

            output[j++] = *p++;
        }

        if (j + 1 >= outputSize)
            return false;
    }

    output[j] = '\0';

    return *p == '"';
}

static bool jsonHasSuccess(const char *json)
{
    const char *p = strstr(json, "\"success\"");

    if (!p)
        return false;

    p = strchr(p, ':');

    if (!p)
        return false;

    p++;

    while (*p == ' ' || *p == '\t')
        p++;

    return strncmp(p, "true", 4) == 0;
}

typedef struct {
    char *buffer;
    size_t capacity;
    size_t length;
} ResponseData;


static size_t writeCallback(void *contents, size_t size, size_t nmemb, void *userp)
{
    size_t realsize = size * nmemb;
    ResponseData *data = (ResponseData *)userp;

    if (!data || !data->buffer || data->capacity == 0)
        return 0;

    size_t available = data->capacity - data->length - 1;

    size_t copySize = realsize < available ? realsize : available;

    if (copySize > 0) {
        memcpy(data->buffer + data->length, contents, copySize);
        data->length += copySize;
        data->buffer[data->length] = '\0';
    }

    return realsize;
}

static Result sendJsonRequest(
    const char *url,
    const char *body,
    char *response,
    size_t responseSize
)
{
    CURL *curl = curl_easy_init();

if (!curl) {
    setStatus("Curl initialization failed.", RED);
    return -1;
}

char curlError[CURL_ERROR_SIZE] = {0};
curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, curlError);

    memset(response, 0, responseSize);

    ResponseData responseData = {
        .buffer = response,
        .capacity = responseSize,
        .length = 0
    };

    struct curl_slist *headers = NULL;

    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, "Accept: application/json");

    if (sessionToken[0] != '\0') {
        char auth[160];

        snprintf(
            auth,
            sizeof(auth),
            "Authorization: Bearer %s",
            sessionToken
        );

        headers = curl_slist_append(headers, auth);
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseData);

    curl_easy_setopt(curl, CURLOPT_CAINFO, "romfs:/cacert.pem");
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);

    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    CURLcode res = curl_easy_perform(curl);

    long httpCode = 0;

    curl_easy_getinfo(
        curl,
        CURLINFO_RESPONSE_CODE,
        &httpCode
    );

   if (res != CURLE_OK) {
    char errorMessage[256];

    const char *details = curlError[0]
        ? curlError
        : curl_easy_strerror(res);

    snprintf(
        errorMessage,
        sizeof(errorMessage),
        "SSL: %.240s",
        details
    );

    setStatus(errorMessage, RED);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    return -1;
}

    char status[128];

    snprintf(
        status,
        sizeof(status),
        "HTTP %ld (%lu bytes)",
        httpCode,
        (unsigned long)responseData.length
    );

    setStatus(status, httpCode >= 200 && httpCode < 300 ? GREEN : RED);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    return 0;
}


static int jsonGetInt(const char *json, const char *key, int fallback)
{
    char keyText[96];
    snprintf(keyText, sizeof(keyText), "\"%s\"", key);
    const char *p = strstr(json, keyText);
    if (!p || !(p = strchr(p, ':'))) return fallback;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p == '-' || (*p >= '0' && *p <= '9')) return atoi(p);
    return fallback;
}

static bool copyJsonObject(const char *start, char *out, size_t outSize, const char **after)
{
    if (!start || *start != '{' || !out || outSize < 3) return false;
    int depth = 0, inString = 0, escaped = 0;
    size_t n = 0;
    for (const char *p = start; *p; p++) {
        char c = *p;
        if (n + 1 >= outSize) return false;
        out[n++] = c;
        if (inString) {
            if (escaped) escaped = 0;
            else if (c == '\\') escaped = 1;
            else if (c == '"') inString = 0;
        } else {
            if (c == '"') inString = 1;
            else if (c == '{') depth++;
            else if (c == '}' && --depth == 0) {
                out[n] = '\0';
                if (after) *after = p + 1;
                return true;
            }
        }
    }
    return false;
}

static bool loadChatHistory(int userId);
static Result getJsonRequest(const char *url, char *response, size_t responseSize);

static void urlEncodeValue(const char *input, char *output, size_t outputSize)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t j = 0;
    for (const unsigned char *p = (const unsigned char *)(input ? input : ""); *p && j + 4 < outputSize; p++) {
        unsigned char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            output[j++] = (char)c;
        } else {
            output[j++] = '%'; output[j++] = hex[c >> 4]; output[j++] = hex[c & 15];
        }
    }
    output[j] = '\0';
}

static bool loadMatchPlayers(void)
{
    char encoded[MATCH_FILTER_COUNT][288];
    for (int i = 0; i < MATCH_FILTER_COUNT; i++) urlEncodeValue(matchFilterValues[i], encoded[i], sizeof(encoded[i]));
    char url[2200];
    snprintf(url, sizeof(url), "%s?action=search&experience=%s&game_type=%s&continent=%s&gender=%s&online=%s&favorite_game=%s",
             MATCHMAKING_URL, encoded[0], encoded[1], encoded[2], encoded[3], encoded[4], encoded[5]);
    setStatus("Finding Nintendo 3DS players...", CYAN);
    if (R_FAILED(getJsonRequest(url, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        char error[160];
        if (jsonGetString(responseBuffer, "message", error, sizeof(error))) setStatus(error, RED);
        else setStatus("Player search failed. Check API/login.", RED);
        return false;
    }
    matchPlayerCount = 0;
    const char *p = strstr(responseBuffer, "\"players\"");
    if (!p || !(p = strchr(p, '['))) { setStatus("No player list returned.", RED); return false; }
    p++;
    while (*p && *p != ']' && matchPlayerCount < MAX_MATCH_PLAYERS) {
        if (*p == '{') {
            char object[1200]; const char *after = NULL;
            if (!copyJsonObject(p, object, sizeof(object), &after)) break;
            MatchPlayer *m = &matchPlayers[matchPlayerCount]; memset(m, 0, sizeof(*m));
            m->userId = jsonGetInt(object, "id", 0);
            jsonGetString(object, "username", m->username, sizeof(m->username));
            jsonGetString(object, "experience", m->experience, sizeof(m->experience));
            jsonGetString(object, "game_type", m->gameType, sizeof(m->gameType));
            jsonGetString(object, "country", m->country, sizeof(m->country));
            jsonGetString(object, "continent", m->continent, sizeof(m->continent));
            jsonGetString(object, "gender", m->gender, sizeof(m->gender));
            jsonGetString(object, "favorite_game", m->favoriteGame, sizeof(m->favoriteGame));
            jsonGetString(object, "friend_code_3ds", m->friendCode3ds, sizeof(m->friendCode3ds));
            jsonGetString(object, "friend_status", m->friendStatus, sizeof(m->friendStatus));
            jsonGetString(object, "avatar_url", m->avatarUrl, sizeof(m->avatarUrl));
            if (m->userId > 0) matchPlayerCount++;
            p = after;
        } else p++;
    }
    if (matchPlayerSelected >= matchPlayerCount) matchPlayerSelected = matchPlayerCount - 1;
    if (matchPlayerSelected < 0) matchPlayerSelected = 0;
    preloadMatchAvatars();
    setStatus(matchPlayerCount ? "A: message  X: profile  Y refresh L/R change filter" : "No matches. L/R selects filter; SELECT edits it.", GREEN);
    return true;
}

static void sendOnlineHeartbeat(void)
{
    if (!loggedIn || !sessionToken[0]) return;
    if (R_SUCCEEDED(sendJsonRequest("https://friendmii.cc/online3.php", "{}", responseBuffer, sizeof(responseBuffer)))) {
    }
}

static void editMatchFilter(void)
{
    char value[96];
    const char *prompt = matchFilterNames[matchFilterSelected];
    if (matchFilterSelected == 5) prompt = "Favorite game title (any game, blank = all)";
    if (matchFilterSelected == 0) prompt = "Experience: beginner/intermediate/advanced/expert or blank";
    if (matchFilterSelected == 1) prompt = "Game type: RPG/Adventure/Action/Puzzle/Strategy/Simulation/Sports";
    if (!askText(prompt, matchFilterValues[matchFilterSelected], value, sizeof(value))) return;
    snprintf(matchFilterValues[matchFilterSelected], sizeof(matchFilterValues[matchFilterSelected]), "%s", value);
    matchPlayerSelected = 0;
    loadMatchPlayers();
}

static bool isAllowedAvatarUrl(const char *url);
static bool loadProfileAvatarFromUrl(const char *url);
static void unloadProfileAvatar(void);

static void requestSelectedPlayer(void)
{
    if (matchPlayerCount <= 0 || matchPlayerSelected < 0 ||
        matchPlayerSelected >= matchPlayerCount) {
        setStatus("No player selected.", MUTED);
        return;
    }

    MatchPlayer *m = &matchPlayers[matchPlayerSelected];
    if (m->userId <= 0) {
        setStatus("Invalid player selected.", RED);
        return;
    }


    activeConversationUserId = m->userId;
    snprintf(activeConversationUsername, sizeof(activeConversationUsername),
             "%s", m->username);
    snprintf(activeConversationAvatarUrl, sizeof(activeConversationAvatarUrl), "%s", m->avatarUrl);
    
  
    cacheListAvatar(0, activeConversationAvatarUrl);

    chatOpen = true;
    chatMessageSelected = 0;
    currentScreen = MENU_MESSAGES;
    loadChatHistory(activeConversationUserId);
}


static bool isAllowedAvatarUrl(const char *url);
static bool loadProfileAvatarFromUrl(const char *url);
static void unloadProfileAvatar(void);


static bool loadViewedProfileLikes(void)
{
    if (!loggedIn || sessionToken[0] == '\0' ||
        viewedProfileUserId <= 0) {
        setStatus("Please log in first.", RED);
        return false;
    }

    char url[192];

    snprintf(
        url, sizeof(url),
        "%s?user_id=%d",
        LIKES_URL,
        viewedProfileUserId
    );

    if (R_FAILED(getJsonRequest(
            url, responseBuffer, sizeof(responseBuffer))) ||
        !jsonHasSuccess(responseBuffer)) {
        char error[160] = "Could not load stars.";
        jsonGetString(responseBuffer, "message", error, sizeof(error));
        setStatus(error, RED);
        return false;
    }

    viewedProfileStars = jsonGetInt(responseBuffer, "stars", 0);
    viewedProfileLiked = false;

    char *liked = strstr(responseBuffer, "\"liked\"");

    if (liked) {
        char *colon = strchr(liked, ':');

        if (colon) {
            while (*++colon == ' ' || *colon == '\t')
                ;

            viewedProfileLiked = strncmp(colon, "true", 4) == 0;
        }
    }

    return true;
}

static Result getJsonRequest(
    const char *url,
    char *response,
    size_t responseSize
)
{
    if (!sessionToken[0]) {
        setStatus("You are not logged in.", RED);
        return -1;
    }

    CURL *curl = curl_easy_init();

    if (!curl) {
        setStatus("Curl initialization failed.", RED);
        return -1;
    }

    memset(response, 0, responseSize);

    ResponseData responseData = {
        .buffer = response,
        .capacity = responseSize,
        .length = 0
    };

    struct curl_slist *headers = NULL;

    headers = curl_slist_append(headers, "Accept: application/json");

    char auth[160];

    snprintf(
        auth,
        sizeof(auth),
        "Authorization: Bearer %s",
        sessionToken
    );

    headers = curl_slist_append(headers, auth);

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseData);

    curl_easy_setopt(curl, CURLOPT_CAINFO, "romfs:/cacert.pem");
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);

    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    CURLcode res = curl_easy_perform(curl);

    long httpCode = 0;

    curl_easy_getinfo(
        curl,
        CURLINFO_RESPONSE_CODE,
        &httpCode
    );

    if (res != CURLE_OK) {
        char errorMessage[256];

        snprintf(
            errorMessage,
            sizeof(errorMessage),
            "Network: %.220s",
            curl_easy_strerror(res)
        );

        setStatus(errorMessage, RED);

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);

        return -1;
    }

    char status[128];

    snprintf(
        status,
        sizeof(status),
        "HTTP %ld (%lu bytes)",
        httpCode,
        (unsigned long)responseData.length
    );

    setStatus(status, httpCode >= 200 && httpCode < 300 ? GREEN : RED);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    return 0;
}

static void toggleViewedProfileLike(void)
{
    if (!matchDetailsOpen || viewedProfileUserId <= 0) {
        setStatus("Open a player profile first.", MUTED);
        return;
    }

    if (viewedProfileUserId == 0) {
        setStatus("Invalid player profile.", RED);
        return;
    }

    char body[128];

    snprintf(
        body, sizeof(body),
        "{\"action\":\"toggle\",\"user_id\":%d}",
        viewedProfileUserId
    );

    setStatus("Updating star...", CYAN);

    if (R_FAILED(sendJsonRequest(
            LIKES_URL, body, responseBuffer, sizeof(responseBuffer))) ||
        !jsonHasSuccess(responseBuffer)) {
        char error[160] = "Could not update star.";
        jsonGetString(responseBuffer, "message", error, sizeof(error));
        setStatus(error, RED);
        return;
    }

    viewedProfileStars = jsonGetInt(responseBuffer, "stars", 0);

    char *liked = strstr(responseBuffer, "\"liked\"");

    if (liked) {
        char *colon = strchr(liked, ':');

        if (colon) {
            while (*++colon == ' ' || *colon == '\t')
                ;

            viewedProfileLiked = strncmp(colon, "true", 4) == 0;
        }
    }

    setStatus(
        viewedProfileLiked ? "Star added!" : "Star removed.",
        GREEN
    );
}

static void showSelectedPlayerDetails(void)
{
    if (matchPlayerCount <= 0 || matchPlayerSelected < 0 || matchPlayerSelected >= matchPlayerCount) {
        setStatus("No player selected.", MUTED);
        return;
    }

    MatchPlayer *m = &matchPlayers[matchPlayerSelected];
    viewedProfileUserId = m->userId;
    viewedProfileStars = 0;
    viewedProfileLiked = false;
    char url[192];
    snprintf(url, sizeof(url), "%s?user_id=%d", PLAYER_PROFILE_URL, m->userId);
    setStatus("Loading player profile...", CYAN);

    if (R_FAILED(getJsonRequest(url, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        char error[160] = "Could not load player profile.";
        jsonGetString(responseBuffer, "message", error, sizeof(error));
        setStatus(error, RED);
        return;
    }

    const char *profileJson = strstr(responseBuffer, "\"profile\"");
    if (!profileJson) {
        setStatus("Player profile data missing.", RED);
        return;
    }

    memset(viewedProfileUsername, 0, sizeof(viewedProfileUsername));
    memset(viewedProfileBio, 0, sizeof(viewedProfileBio));
    memset(viewedProfileFavoriteGame, 0, sizeof(viewedProfileFavoriteGame));
    memset(viewedProfileExperience, 0, sizeof(viewedProfileExperience));
    memset(viewedProfileGameType, 0, sizeof(viewedProfileGameType));
    memset(viewedProfileCountry, 0, sizeof(viewedProfileCountry));
    memset(viewedProfileGender, 0, sizeof(viewedProfileGender));
    memset(viewedProfileBirthday, 0, sizeof(viewedProfileBirthday));
    memset(viewedProfile3dsCode, 0, sizeof(viewedProfile3dsCode));
    memset(viewedProfileGames, 0, sizeof(viewedProfileGames));

    jsonGetString(profileJson, "username", viewedProfileUsername, sizeof(viewedProfileUsername));
    jsonGetString(profileJson, "bio", viewedProfileBio, sizeof(viewedProfileBio));
    jsonGetString(profileJson, "favorite_game", viewedProfileFavoriteGame, sizeof(viewedProfileFavoriteGame));
    jsonGetString(profileJson, "experience", viewedProfileExperience, sizeof(viewedProfileExperience));
    jsonGetString(profileJson, "game_type", viewedProfileGameType, sizeof(viewedProfileGameType));
    jsonGetString(profileJson, "country", viewedProfileCountry, sizeof(viewedProfileCountry));
    jsonGetString(profileJson, "gender", viewedProfileGender, sizeof(viewedProfileGender));
    jsonGetString(profileJson, "birthday", viewedProfileBirthday, sizeof(viewedProfileBirthday));
    jsonGetString(profileJson, "friend_code_3ds", viewedProfile3dsCode, sizeof(viewedProfile3dsCode));
    jsonGetString(profileJson, "games_text", viewedProfileGames, sizeof(viewedProfileGames));

    char avatarUrl[sizeof(profileAvatarUrl)] = "";
    if (jsonGetString(profileJson, "avatar_url", avatarUrl, sizeof(avatarUrl)) &&
        isAllowedAvatarUrl(avatarUrl)) {
        if (!profileAvatarTextureLoaded || strcmp(profileAvatarUrl, avatarUrl) != 0) {
            if (loadProfileAvatarFromUrl(avatarUrl)) {
                snprintf(profileAvatarUrl, sizeof(profileAvatarUrl), "%s", avatarUrl);
            }
        }
    } else {
        unloadProfileAvatar();
    }


    viewedProfilePage = 0;
    matchDetailsOpen = true;

    if (loadViewedProfileLikes()) {
        setStatus(
            "Profile loaded. Y: star/unstar. LEFT/RIGHT for more. A: message.",
        GREEN
    );
    } else {
        setStatus("Profile loaded; stars unavailable.", MUTED);
    }
}

static bool loadConversations(void)
{
    char url[128];
    snprintf(url, sizeof(url), "%s?action=conversations", MESSAGES_URL);
    setStatus("Loading conversations...", CYAN);
    if (R_FAILED(getJsonRequest(url, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        setStatus("Cannot load conversations. Check login/API.", RED);
        return false;
    }
    totalUnreadCount = jsonGetInt(responseBuffer, "total_unread", 0);
    if (totalUnreadCount < 0) totalUnreadCount = 0;
    conversationCount = 0;
    const char *p = strstr(responseBuffer, "\"conversations\"");
    if (!p || !(p = strchr(p, '['))) { setStatus("No conversation list returned.", RED); return false; }
    p++;
    while (*p && *p != ']' && conversationCount < MAX_CONVERSATIONS) {
        if (*p == '{') {
            char object[1024]; const char *after = NULL;
            if (!copyJsonObject(p, object, sizeof(object), &after)) break;
            Conversation *c = &conversations[conversationCount];
            memset(c, 0, sizeof(*c));
            c->userId = jsonGetInt(object, "user_id", 0);
            c->unreadCount = jsonGetInt(object, "unread_count", 0);
            jsonGetString(object, "username", c->username, sizeof(c->username));
            jsonGetString(object, "last_message", c->lastMessage, sizeof(c->lastMessage));
            jsonGetString(object, "last_message_at", c->lastMessageAt, sizeof(c->lastMessageAt));
            jsonGetString(object, "avatar_url", c->avatarUrl, sizeof(c->avatarUrl));
            if (c->userId > 0) conversationCount++;
            p = after;
        } else p++;
    }
    if (conversationSelected >= conversationCount) conversationSelected = conversationCount - 1;
    if (conversationSelected < 0) conversationSelected = 0;
    preloadConversationAvatars();
    setStatus(conversationCount ? "Conversations loaded. A: open, Y: refresh." : "No conversations yet.", GREEN);
    return true;
}

static bool refreshUnreadCount(void)
{
    char url[128];
    snprintf(url, sizeof(url), "%s?action=conversations", MESSAGES_URL);

    if (R_FAILED(getJsonRequest(url, responseBuffer, sizeof(responseBuffer))) ||
        !jsonHasSuccess(responseBuffer)) {
        return false;
    }

    int unread = jsonGetInt(responseBuffer, "total_unread", 0);
    totalUnreadCount = unread > 0 ? unread : 0;
    return true;
}

static bool loadChatHistory(int userId)
{
    char url[160];
    snprintf(url, sizeof(url), "%s?action=history&user_id=%d", MESSAGES_URL, userId);
    if (R_FAILED(getJsonRequest(url, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        setStatus("Cannot load chat history.", RED); return false;
    }
    chatMessageCount = 0;
    const char *p = strstr(responseBuffer, "\"messages\"");
    if (!p || !(p = strchr(p, '['))) { setStatus("No message history returned.", RED); return false; }
    p++;
    ChatMessage temp[MAX_CHAT_MESSAGES]; int count = 0;
    while (*p && *p != ']' && count < MAX_CHAT_MESSAGES) {
        if (*p == '{') {
            char object[1024]; const char *after = NULL;
            if (!copyJsonObject(p, object, sizeof(object), &after)) break;
            ChatMessage *m = &temp[count]; memset(m, 0, sizeof(*m));
            m->id = (long long)jsonGetInt(object, "id", 0);
            m->senderId = jsonGetInt(object, "sender_id", 0);
            jsonGetString(object, "message", m->message, sizeof(m->message));
            jsonGetString(object, "created_at", m->createdAt, sizeof(m->createdAt));
            count++; p = after;
        } else p++;
    }
  
    int start = count > MAX_CHAT_MESSAGES ? count - MAX_CHAT_MESSAGES : 0;
    for (int i = start; i < count; i++) chatMessages[chatMessageCount++] = temp[i];
    int firstVisibleMessage = chatMessageCount > 5 ? chatMessageCount - 5 : 0;
    if (chatMessageCount == 0) chatMessageSelected = 0;
    else if (chatMessageSelected < firstVisibleMessage || chatMessageSelected >= chatMessageCount) chatMessageSelected = chatMessageCount - 1;
    char body[64]; snprintf(body, sizeof(body), "{\"user_id\":%d}", userId);
    if (R_SUCCEEDED(sendJsonRequest("https://friendmii.cc/messages3.php?action=read", body, responseBuffer, sizeof(responseBuffer)))) {
     
    }
    refreshUnreadCount();
    setStatus("Chat loaded. X: send, Y: refresh, B: back.", GREEN);
    return true;
}

static void editSelectedChatMessage(void)
{
    if (chatMessageCount <= 0 || chatMessageSelected < 0 || chatMessageSelected >= chatMessageCount) {
        setStatus("Select a message first with UP/DOWN.", MUTED); return;
    }
    ChatMessage *m = &chatMessages[chatMessageSelected];
    if (m->senderId != activeConversationUserId) {
        setStatus("You can only edit your own messages.", RED); return;
    }
    char updated[INPUT_SIZE], escaped[INPUT_SIZE * 2], body[INPUT_SIZE * 2 + 160];
    if (!askText("Edit your message", m->message, updated, sizeof(updated))) return;
    if (!jsonEscape(updated, escaped, sizeof(escaped))) { setStatus("Message is too long.", RED); return; }
    snprintf(body, sizeof(body), "{\"user_id\":%d,\"message_id\":%lld,\"message\":\"%s\"}", activeConversationUserId, m->id, escaped);
    if (R_FAILED(sendJsonRequest("https://friendmii.cc/messages3.php?action=edit", body, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        char error[160] = "Could not edit message."; jsonGetString(responseBuffer, "message", error, sizeof(error)); setStatus(error, RED); return;
    }
    loadChatHistory(activeConversationUserId); setStatus("Message edited.", GREEN);
}

static void deleteSelectedChatMessage(void)
{
    if (chatMessageCount <= 0 || chatMessageSelected < 0 || chatMessageSelected >= chatMessageCount) {
        setStatus("Select a message first with UP/DOWN.", MUTED); return;
    }
    ChatMessage *m = &chatMessages[chatMessageSelected];
    if (m->senderId != activeConversationUserId) {
        setStatus("You can only delete your own messages.", RED); return;
    }
    char body[160];
    snprintf(body, sizeof(body), "{\"user_id\":%d,\"message_id\":%lld}", activeConversationUserId, m->id);
    if (R_FAILED(sendJsonRequest("https://friendmii.cc/messages3.php?action=delete", body, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        char error[160] = "Could not delete message."; jsonGetString(responseBuffer, "message", error, sizeof(error)); setStatus(error, RED); return;
    }
    loadChatHistory(activeConversationUserId); setStatus("Message deleted.", GREEN);
}

static void sendChatMessage(void)
{
    char message[INPUT_SIZE], escaped[INPUT_SIZE * 2], body[INPUT_SIZE * 2 + 128];
    if (!askText("Write your message", "", message, sizeof(message))) return;
    if (!jsonEscape(message, escaped, sizeof(escaped))) { setStatus("Message is too long.", RED); return; }
    snprintf(body, sizeof(body), "{\"user_id\":%d,\"message\":\"%s\"}", activeConversationUserId, escaped);
    setStatus("Sending message...", CYAN);
    if (R_FAILED(sendJsonRequest("https://friendmii.cc/messages3.php?action=send", body, responseBuffer, sizeof(responseBuffer))) || !jsonHasSuccess(responseBuffer)) {
        char error[160];
        if (jsonGetString(responseBuffer, "message", error, sizeof(error))) setStatus(error, RED);
        else setStatus("Message could not be sent.", RED);
        return;
    }
    loadChatHistory(activeConversationUserId);
    setStatus("Message sent!", GREEN);
}

static bool isAllowedAvatarUrl(const char *url)
{
    const char *prefix = "https://friendmii.cc/avatars/";

    if (!url || strncmp(url, prefix, strlen(prefix)) != 0)
        return false;

   
    if (strchr(url, '\\') || strchr(url, '\r') || strchr(url, '\n'))
        return false;

    const char *filename = url + strlen(prefix);

    if (*filename == '\0' ||
        strstr(filename, "..") != NULL ||
        strchr(filename, '?') != NULL ||
        strchr(filename, '#') != NULL) {
        return false;
    }

    return true;
}

static bool loadProfileAvatarFromUrl(const char *url)
{
    if (!isAllowedAvatarUrl(url)) {
        setStatus("Avatar URL not allowed.", RED);
        return false;
    }

    u8 *downloadBuffer = (u8 *)linearAlloc(AVATAR_DOWNLOAD_MAX);

    if (!downloadBuffer) {
        setStatus("Not enough memory for avatar.", RED);
        return false;
    }

    httpcContext context;
    Result result = httpcOpenContext(
        &context, HTTPC_METHOD_GET, url, 1
    );

    if (R_FAILED(result)) {
        linearFree(downloadBuffer);
        setStatus("Cannot open avatar connection.", RED);
        return false;
    }

    result = httpcAddRequestHeaderField(
        &context, "Accept", "image/png, image/jpeg"
    );

    if (R_SUCCEEDED(result))
        result = httpcBeginRequest(&context);

    u32 statusCode = 0;

    if (R_SUCCEEDED(result))
        result = httpcGetResponseStatusCode(&context, &statusCode);

    if (R_FAILED(result) || statusCode != 200) {
        httpcCloseContext(&context);
        linearFree(downloadBuffer);
        setStatus("Avatar download request failed.", RED);
        return false;
    }

    u32 downloaded = 0;
    u32 total = 0;

    result = httpcGetDownloadSizeState(&context, &downloaded, &total);

    if (R_FAILED(result) ||
        (total != 0 && total > AVATAR_DOWNLOAD_MAX)) {
        httpcCloseContext(&context);
        linearFree(downloadBuffer);
        setStatus("Avatar image is too large.", RED);
        return false;
    }

    size_t actual = 0;
    unsigned pendingPolls = 0;

    while (actual < AVATAR_DOWNLOAD_MAX) {
        u32 chunk = 0;
        result = httpcDownloadData(
            &context,
            downloadBuffer + actual,
            (u32)(AVATAR_DOWNLOAD_MAX - actual),
            &chunk
        );

        if (chunk > AVATAR_DOWNLOAD_MAX - actual) {
            result = MAKERESULT(RL_PERMANENT, RS_INVALIDSTATE, RM_APPLICATION, 3);
            break;
        }

        actual += chunk;

        if (result == HTTPC_RESULTCODE_DOWNLOADPENDING) {
            if (chunk == 0 || actual >= AVATAR_DOWNLOAD_MAX || ++pendingPolls > 600) {
                result = MAKERESULT(RL_PERMANENT, RS_INVALIDSTATE, RM_APPLICATION, 4);
                break;
            }
            svcSleepThread(10000000ULL); 
            continue;
        }
        pendingPolls = 0;

        break;
    }

    httpcCloseContext(&context);

    if (R_FAILED(result) || actual == 0 || actual >= AVATAR_DOWNLOAD_MAX) {
        linearFree(downloadBuffer);
        setStatus("Avatar download incomplete.", RED);
        return false;
    }

    int width = 0;
    int height = 0;
    int components = 0;

    if (!stbi_info_from_memory(
            downloadBuffer, (int)actual,
            &width, &height, &components) ||
        width <= 0 || height <= 0 ||
        width > 2048 || height > 2048) {
        linearFree(downloadBuffer);
        setStatus("Invalid avatar image.", RED);
        return false;
    }

    unsigned char *pixels = stbi_load_from_memory(
        downloadBuffer,
        (int)actual,
        &width,
        &height,
        &components,
        4
    );

    linearFree(downloadBuffer);

    if (!pixels) {
        setStatus("Cannot decode avatar image.", RED);
        return false;
    }

    const int size = avatarTextureTargetSize;
    const size_t textureBytes = (size_t)size * size * 4;

    u8 *swizzled = (u8 *)linearAlloc(textureBytes);

    if (!swizzled) {
        stbi_image_free(pixels);
        setStatus("Not enough memory for texture.", RED);
        return false;
    }

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int rotatedX = size - 1 - y;
            int rotatedY = x;
            int srcX = (int)((int64_t)rotatedX * width / size);
            int srcY = (int)((int64_t)rotatedY * height / size);

            const u8 *src =
                pixels + ((size_t)srcY * width + srcX) * 4;

            int tileX = x / 8;
            int tileY = y / 8;

            int px = x & 7;
            int py = y & 7;

            int morton =
                (px & 1) |
                ((py & 1) << 1) |
                ((px & 2) << 1) |
                ((py & 2) << 2) |
                ((px & 4) << 2) |
                ((py & 4) << 3);

            size_t pixelIndex =
                ((size_t)tileY * (size / 8) + tileX) * 64
                + (size_t)morton;

            u8 *dst = swizzled + pixelIndex * 4;

            dst[0] = src[3]; 
            dst[1] = src[2]; 
            dst[2] = src[1]; 
            dst[3] = src[0]; 
        }
    }

    stbi_image_free(pixels);

    C3D_Tex newTexture;

    if (!C3D_TexInit(&newTexture, size, size, GPU_RGBA8)) {
        linearFree(swizzled);
        setStatus("Cannot create avatar texture.", RED);
        return false;
    }

    C3D_TexUpload(&newTexture, swizzled);
    linearFree(swizzled);

    C3D_TexSetFilter(&newTexture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&newTexture, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);

    
    if (profileAvatarTextureLoaded)
        C3D_TexDelete(&profileAvatarTexture);

    profileAvatarTexture = newTexture;

    profileAvatarSubTexture.width = size;
    profileAvatarSubTexture.height = size;
    profileAvatarSubTexture.left = 0.0f;
    profileAvatarSubTexture.top = 0.0f;
    profileAvatarSubTexture.right = 1.0f;
    profileAvatarSubTexture.bottom = 1.0f;

    profileAvatarImage.tex = &profileAvatarTexture;
    profileAvatarImage.subtex = &profileAvatarSubTexture;

    profileAvatarTextureLoaded = true;

    return true;
}

static void unloadProfileAvatar(void)
{
    if (profileAvatarTextureLoaded) {
        C3D_TexDelete(&profileAvatarTexture);
        profileAvatarTextureLoaded = false;
    }

    profileAvatarUrl[0] = '\0';
}


static void cacheListAvatar(int slot, const char *url)
{
    if (slot < 0 || slot >= LIST_AVATAR_CACHE_SIZE) return;
    ListAvatarCacheEntry *entry = &listAvatarCache[slot];
    if (!url || !url[0] || !isAllowedAvatarUrl(url)) {
        if (entry->loaded) C3D_TexDelete(&entry->texture);
        memset(entry, 0, sizeof(*entry));
        return;
    }
    if (entry->loaded && strcmp(entry->url, url) == 0) return;
    if (entry->loaded) C3D_TexDelete(&entry->texture);
    memset(entry, 0, sizeof(*entry));

    C3D_Tex savedTexture = profileAvatarTexture;
    C2D_Image savedImage = profileAvatarImage;
    Tex3DS_SubTexture savedSubTexture = profileAvatarSubTexture;
    bool savedLoaded = profileAvatarTextureLoaded;
    char savedUrl[sizeof(profileAvatarUrl)];
    memcpy(savedUrl, profileAvatarUrl, sizeof(savedUrl));
    profileAvatarTextureLoaded = false;
    profileAvatarUrl[0] = '\0';

    int savedTargetSize = avatarTextureTargetSize;
    avatarTextureTargetSize = LIST_AVATAR_TEXTURE_SIZE;
    bool ok = loadProfileAvatarFromUrl(url);
    avatarTextureTargetSize = savedTargetSize;
    if (ok && profileAvatarTextureLoaded) {
        entry->texture = profileAvatarTexture;
        entry->subTexture = profileAvatarSubTexture;
        entry->image.tex = &entry->texture;
        entry->image.subtex = &entry->subTexture;
        entry->loaded = true;
        snprintf(entry->url, sizeof(entry->url), "%s", url);
    }
    profileAvatarTexture = savedTexture;
    profileAvatarImage = savedImage;
    profileAvatarSubTexture = savedSubTexture;
    profileAvatarTextureLoaded = savedLoaded;
    memcpy(profileAvatarUrl, savedUrl, sizeof(profileAvatarUrl));
    profileAvatarImage.tex = &profileAvatarTexture;
    profileAvatarImage.subtex = &profileAvatarSubTexture;
}

static void preloadConversationAvatars(void)
{
    for (int i = 0; i < LIST_AVATAR_CACHE_SIZE; i++)
        cacheListAvatar(i, i < conversationCount ? conversations[i].avatarUrl : "");
}

static void preloadMatchAvatars(void)
{
}

static void unloadListAvatars(void)
{
    for (int i = 0; i < LIST_AVATAR_CACHE_SIZE; i++) {
        if (listAvatarCache[i].loaded) C3D_TexDelete(&listAvatarCache[i].texture);
        memset(&listAvatarCache[i], 0, sizeof(listAvatarCache[i]));
    }
}

static void appendFriendCode(const char *label, const char *key, const char *json, char *output, size_t outputSize)
{
    char code[128] = "";
    size_t used;

    if (!jsonGetString(json, key, code, sizeof(code)) || code[0] == '\0')
        return;

    used = strlen(output);
    if (used >= outputSize - 1)
        return;

    snprintf(output + used, outputSize - used, "%s%s: %s",
             used ? "\n" : "", label, code);
}

static Result fetchProfile(void)
{
    httpcContext context;
    Result result;
    char authorization[160];

    memset(responseBuffer, 0, sizeof(responseBuffer));

    if (sessionToken[0] == '\0') {
        setStatus("Please log in first.", RED);
        return -1;
    }

    snprintf(
        authorization,
        sizeof(authorization),
        "Bearer %s",
        sessionToken
    );

    result = httpcOpenContext(
        &context,
        HTTPC_METHOD_GET,
        PROFILE_URL,
        1
    );

    if (R_FAILED(result)) {
        setStatus("Cannot open profile connection.", RED);
        return result;
    }

    result = httpcAddRequestHeaderField(
        &context, "Authorization", authorization
    );

    if (R_FAILED(result)) {
        httpcCloseContext(&context);
        setStatus("Cannot send authentication.", RED);
        return result;
    }

    result = httpcAddRequestHeaderField(
        &context, "Accept", "application/json"
    );

    if (R_FAILED(result)) {
        httpcCloseContext(&context);
        setStatus("Cannot set response format.", RED);
        return result;
    }

    result = httpcBeginRequest(&context);

    if (R_FAILED(result)) {
        httpcCloseContext(&context);
        setStatus("Profile request failed.", RED);
        return result;
    }

    u32 statusCode = 0;
    result = httpcGetResponseStatusCode(&context, &statusCode);

    if (R_FAILED(result)) {
        httpcCloseContext(&context);
        setStatus("Cannot read server response.", RED);
        return result;
    }

    if (statusCode != 200) {
        httpcCloseContext(&context);

        if (statusCode == 401) {
            setStatus("Session expired. Please log in again.", RED);
        } else {
            setStatus("Profile server returned an error.", RED);
        }

        return -1;
    }

    u32 downloaded = 0;
    u32 total = 0;

    result = httpcGetDownloadSizeState(
        &context, &downloaded, &total
    );

    if (R_FAILED(result)) {
        httpcCloseContext(&context);
        setStatus("Cannot read profile size.", RED);
        return result;
    }

    size_t actual = 0;
    const size_t responseCapacity = sizeof(responseBuffer) - 1;

    while (actual < responseCapacity) {
        u32 chunk = 0;
        result = httpcDownloadData(
            &context,
            (u8 *)responseBuffer + actual,
            (u32)(responseCapacity - actual),
            &chunk
        );

        if (chunk > responseCapacity - actual) {
            httpcCloseContext(&context);
            setStatus("Invalid profile response size.", RED);
            return MAKERESULT(RL_PERMANENT, RS_INVALIDSTATE, RM_APPLICATION, 5);
        }

        actual += chunk;

        if (result == HTTPC_RESULTCODE_DOWNLOADPENDING) {
    if (chunk == 0 || actual >= responseCapacity) {
        httpcCloseContext(&context);
        setStatus("Profile response is too large.", RED);
        return MAKERESULT(RL_PERMANENT, RS_INVALIDSTATE, RM_APPLICATION, 6);
    }

    svcSleepThread(10000000ULL);
    continue;
}

        if (R_FAILED(result)) {
            httpcCloseContext(&context);
            setStatus("Profile download failed.", RED);
            return result;
        }

        break;
    }

    httpcCloseContext(&context);
    responseBuffer[actual] = '\0';

    if (!jsonHasSuccess(responseBuffer)) {
        setStatus("Invalid profile response.", RED);
        return -1;
    }

    char *profileJson = strstr(responseBuffer, "\"profile\"");

    if (!profileJson) {
        setStatus("Profile data missing.", RED);
        return -1;
    }

    profileBio[0] = '\0';
    profileFavoriteGame[0] = '\0';
    profileExperience[0] = '\0';
    profileCodes[0] = '\0';
    profileContinent[0] = '\0';
    profileCountry[0] = '\0';
    profileGender[0] = '\0';
    profileBirthday[0] = '\0';
    profileGameType[0] = '\0';
    profileCreatedAt[0] = '\0';
    profileAvatar[0] = '\0';
    profileGames[0] = '\0';
    profileMiiName[0] = '\0';
    profileMiiImage[0] = '\0';
    profileStars = 0;

    jsonGetString(
        profileJson, "username",
        currentUsername, sizeof(currentUsername)
    );

    jsonGetString(
        profileJson, "bio",
        profileBio, sizeof(profileBio)
    );

    jsonGetString(
        profileJson, "continent",
        profileContinent, sizeof(profileContinent)
    );

    jsonGetString(
        profileJson, "country",
        profileCountry, sizeof(profileCountry)
    );

    jsonGetString(
        profileJson, "gender",
        profileGender, sizeof(profileGender)
    );

    jsonGetString(
        profileJson, "birthday",
        profileBirthday, sizeof(profileBirthday)
    );

    jsonGetString(
        profileJson, "experience",
        profileExperience, sizeof(profileExperience)
    );

    jsonGetString(
        profileJson, "game_type",
        profileGameType, sizeof(profileGameType)
    );
    if (profileGameType[0] == '\0') {
        jsonGetString(
            profileJson, "favorite_game_types",
            profileGameType, sizeof(profileGameType)
        );
    }

    jsonGetString(
        profileJson, "favorite_game",
        profileFavoriteGame, sizeof(profileFavoriteGame)
    );

    jsonGetString(
        profileJson, "created_at",
        profileCreatedAt, sizeof(profileCreatedAt)
    );

    jsonGetString(
        profileJson, "avatar",
        profileAvatar, sizeof(profileAvatar)
    );

    char *stars = strstr(profileJson, "\"stars\"");

    if (stars) {
        stars = strchr(stars, ':');

        if (stars)
            profileStars = atoi(stars + 1);
    }

    char *codes = strstr(profileJson, "\"friend_codes\"");

    if (codes) {
       
        appendFriendCode("Switch 2", "switch2", codes, profileCodes, sizeof(profileCodes));
        appendFriendCode("Switch", "switch", codes, profileCodes, sizeof(profileCodes));
        appendFriendCode("3DS", "3ds", codes, profileCodes, sizeof(profileCodes));
        appendFriendCode("Wii U", "wii_u", codes, profileCodes, sizeof(profileCodes));
        appendFriendCode("Wii", "wii", codes, profileCodes, sizeof(profileCodes));
        appendFriendCode("DS", "ds", codes, profileCodes, sizeof(profileCodes));
    
        if (!strstr(profileCodes, "Wii U:"))
            appendFriendCode("Wii U", "wiiu", codes, profileCodes, sizeof(profileCodes));
        if (!strstr(profileCodes, "Switch 2:"))
            appendFriendCode("Switch 2", "switch_2", codes, profileCodes, sizeof(profileCodes));
    }

   
    char *mii = strstr(profileJson, "\"mii_qr_codes\"");

    if (mii) {
        jsonGetString(
            mii, "mii_name",
            profileMiiName, sizeof(profileMiiName)
        );

        jsonGetString(
            mii, "image",
            profileMiiImage, sizeof(profileMiiImage)
        );
    }

    profileLoaded = true;
    profilePage = 0;
    setStatus("Profile loaded successfully!", GREEN);


    char avatarUrl[sizeof(profileAvatarUrl)] = "";

    if (jsonGetString(
            profileJson, "avatar_url",
            avatarUrl, sizeof(avatarUrl)) &&
        isAllowedAvatarUrl(avatarUrl)) {

        if (!profileAvatarTextureLoaded ||
            strcmp(profileAvatarUrl, avatarUrl) != 0) {
            if (loadProfileAvatarFromUrl(avatarUrl)) {
                snprintf(profileAvatarUrl, sizeof(profileAvatarUrl),
                         "%s", avatarUrl);
                setStatus("Profile and avatar loaded.", GREEN);
            }
          
        }
    } else {
        unloadProfileAvatar();
        setStatus("Profile loaded; no valid avatar URL.", MUTED);
    }

    return 0;
}

static void registerAccount(void)
{
    char username[INPUT_SIZE];
    char email[INPUT_SIZE];
    char password[INPUT_SIZE];
    char confirmPassword[INPUT_SIZE];
    char escapedUsername[INPUT_SIZE * 2];
    char escapedEmail[INPUT_SIZE * 2];
    char escapedPassword[INPUT_SIZE * 2];
    char escapedConfirm[INPUT_SIZE * 2];
    char body[2048];

    if (!askText("Username", "", username, sizeof(username))) {
        setStatus("Registration cancelled.", MUTED);
        return;
    }

    if (!askText("Email address", "", email, sizeof(email))) {
        setStatus("Registration cancelled.", MUTED);
        return;
    }

    if (!askText("Password", "", password, sizeof(password))) {
        setStatus("Registration cancelled.", MUTED);
        return;
    }

    if (!askText("Confirm password", "", confirmPassword, sizeof(confirmPassword))) {
        setStatus("Registration cancelled.", MUTED);
        return;
    }

    if (!jsonEscape(username, escapedUsername, sizeof(escapedUsername)) ||
        !jsonEscape(email, escapedEmail, sizeof(escapedEmail)) ||
        !jsonEscape(password, escapedPassword, sizeof(escapedPassword)) ||
        !jsonEscape(confirmPassword, escapedConfirm, sizeof(escapedConfirm))) {
        setStatus("Invalid input.", RED);
        return;
    }

    snprintf(
        body,
        sizeof(body),
        "{\"username\":\"%s\",\"email\":\"%s\",\"password\":\"%s\",\"confirm_password\":\"%s\"}",
        escapedUsername,
        escapedEmail,
        escapedPassword,
        escapedConfirm
    );

    setStatus("Creating your account...", CYAN);

    Result result = sendJsonRequest(
        REGISTER_URL,
        body,
        responseBuffer,
        sizeof(responseBuffer)
    );

    memset(password, 0, sizeof(password));
    memset(confirmPassword, 0, sizeof(confirmPassword));

    if (R_FAILED(result)) {
        return;
    }

    if (jsonHasSuccess(responseBuffer)) {
        setStatus("Account created! Check your email.", GREEN);
    } else {
        char message[192];

        if (jsonGetString(responseBuffer, "message", message, sizeof(message)))
            setStatus(message, RED);
        else
            setStatus("Registration failed.", RED);
    }
}

static void loginAccount(void)
{
    char username[INPUT_SIZE];
    char password[INPUT_SIZE];
    char escapedUsername[INPUT_SIZE * 2];
    char escapedPassword[INPUT_SIZE * 2];
    char body[2048];

    if (!askText("Username or email", "", username, sizeof(username))) {
        setStatus("Login cancelled.", MUTED);
        return;
    }

    if (!askText("Password", "", password, sizeof(password))) {
        setStatus("Login cancelled.", MUTED);
        return;
    }

    if (!jsonEscape(username, escapedUsername, sizeof(escapedUsername)) ||
        !jsonEscape(password, escapedPassword, sizeof(escapedPassword))) {
        setStatus("Invalid input.", RED);
        memset(password, 0, sizeof(password));
        return;
    }

    snprintf(
        body,
        sizeof(body),
        "{\"username\":\"%s\",\"password\":\"%s\"}",
        escapedUsername,
        escapedPassword
    );

    setStatus("Connecting to Friendmii...", CYAN);

    Result result = sendJsonRequest(
        LOGIN_URL,
        body,
        responseBuffer,
        sizeof(responseBuffer)
    );

    memset(password, 0, sizeof(password));

    if (R_FAILED(result)) {
        return;
    }

    if (!jsonHasSuccess(responseBuffer)) {
        char message[192];

        if (jsonGetString(responseBuffer, "message", message, sizeof(message)))
            setStatus(message, RED);
        else
            setStatus("Login failed.", RED);

        return;
    }

    if (!jsonGetString(responseBuffer, "token", sessionToken, sizeof(sessionToken))) {
        setStatus("Server response has no token.", RED);
        return;
    }

    if (!jsonGetString(responseBuffer, "user", currentUsername, sizeof(currentUsername))) {
        char userObject[512];

        if (jsonGetString(responseBuffer, "username", currentUsername, sizeof(currentUsername))) {
        } else if (jsonGetString(responseBuffer, "message", userObject, sizeof(userObject))) {
            snprintf(currentUsername, sizeof(currentUsername), "%s", username);
        } else {
            snprintf(currentUsername, sizeof(currentUsername), "%s", username);
        }
    }

    char actualUsername[INPUT_SIZE];

    if (jsonGetString(responseBuffer, "username", actualUsername, sizeof(actualUsername)))
        snprintf(currentUsername, sizeof(currentUsername), "%s", actualUsername);
    else
        snprintf(currentUsername, sizeof(currentUsername), "%s", username);

    loggedIn = true;
    selected = 0;
    currentScreen = MENU_HOME;
    totalUnreadCount = 0;
    messagePollFrames = 0;
    refreshUnreadCount();

    rebuildVisibleItems();

    setStatus("Successfully logged in!", GREEN);
}

static void logoutAccount(void)
{
    unloadListAvatars();
    memset(sessionToken, 0, sizeof(sessionToken));
    memset(currentUsername, 0, sizeof(currentUsername));
    unloadProfileAvatar();
    profileLoaded = false;
    conversationCount = 0;
    chatMessageCount = 0;
    chatOpen = false;
    totalUnreadCount = 0;
    messagePollFrames = 0;

    loggedIn = false;
    selected = 0;
    currentScreen = MENU_LOGIN;

    rebuildVisibleItems();

    setStatus("You have been logged out.", MUTED);
}

static bool settingsCopy(const char *json, const char *key, char *out, size_t outSize)
{
    if (!jsonGetString(json, key, out, outSize)) {
        out[0] = '\0';
        return false;
    }
    return true;
}


static void forgotPassword(void)
{
    char email[INPUT_SIZE];
    char escapedEmail[INPUT_SIZE * 2];
    char body[1024];
    char message[192];

    if (!askText(
            "Enter your account email",
            "",
            email,
            sizeof(email))) {
        setStatus("Password reset cancelled.", MUTED);
        return;
    }

    if (!jsonEscape(
            email,
            escapedEmail,
            sizeof(escapedEmail))) {
        setStatus("Invalid email address.", RED);
        memset(email, 0, sizeof(email));
        return;
    }

    snprintf(
        body,
        sizeof(body),
        "{\"email\":\"%s\"}",
        escapedEmail
    );

    setStatus("Requesting password reset...", CYAN);

    Result result = sendJsonRequest(
        FORGOT_PASSWORD_URL,
        body,
        responseBuffer,
        sizeof(responseBuffer)
    );

    memset(email, 0, sizeof(email));

    if (R_FAILED(result)) {
        char errorMsg[64];
        snprintf(errorMsg, sizeof(errorMsg), "Err: 0x%08lX", result);
        setStatus(errorMsg, RED);
        return;
    }

    if (jsonHasSuccess(responseBuffer)) {
        setStatus("Check your email for the reset link.", GREEN);
    } else if (jsonGetString(
                   responseBuffer,
                   "message",
                   message,
                   sizeof(message))) {
        setStatus(message, RED);
    } else {
        setStatus("Unable to request password reset.", RED);
    }
}


static bool loadSettings(void)
{
    char body[] = "{\"action\":\"get\"}";
    if (!loggedIn || !sessionToken[0]) {
        setStatus("Please log in first.", RED);
        return false;
    }
    setStatus("Loading profile settings...", CYAN);
    Result result = sendJsonRequest(SETTINGS_URL, body, responseBuffer, sizeof(responseBuffer));
    if (R_FAILED(result) || !jsonHasSuccess(responseBuffer)) {
        char message[192] = "Could not load settings.";
        jsonGetString(responseBuffer, "message", message, sizeof(message));
        setStatus(message, RED);
        return false;
    }
    char *settings = strstr(responseBuffer, "\"settings\"");
    if (!settings) {
        setStatus("Settings data missing from response.", RED);
        return false;
    }
    settingsCopy(settings, "username", currentUsername, sizeof(currentUsername));
    settingsCopy(settings, "bio", profileBio, sizeof(profileBio));
    settingsCopy(settings, "birthday", profileBirthday, sizeof(profileBirthday));
    settingsCopy(settings, "continent", profileContinent, sizeof(profileContinent));
    settingsCopy(settings, "gender", profileGender, sizeof(profileGender));
    settingsCopy(settings, "game_type", profileGameType, sizeof(profileGameType));
    settingsCopy(settings, "favorite_game", profileFavoriteGame, sizeof(profileFavoriteGame));
    settingsCopy(settings, "experience", profileExperience, sizeof(profileExperience));
    settingsCopy(settings, "friend_code_ds", settingsCodeDS, sizeof(settingsCodeDS));
    settingsCopy(settings, "friend_code_wii", settingsCodeWii, sizeof(settingsCodeWii));
    settingsCopy(settings, "friend_code_wiiu", settingsCodeWiiU, sizeof(settingsCodeWiiU));
    settingsCopy(settings, "friend_code_3ds", settingsCode3DS, sizeof(settingsCode3DS));
    settingsCopy(settings, "friend_code_switch", settingsCodeSwitch, sizeof(settingsCodeSwitch));
    settingsCopy(settings, "friend_code_switch2", settingsCodeSwitch2, sizeof(settingsCodeSwitch2));
    settingsLoaded = true;
    if (settingsSelected >= SETTINGS_FIELD_COUNT) settingsSelected = 0;
    if (settingsSelected < settingsScroll) settingsScroll = settingsSelected;
    setStatus("Settings loaded. UP/DOWN select  A edit  X save  Y reload", GREEN);
    return true;
}

static void editSettingsField(void)
{
    char *field = NULL;
    size_t fieldSize = 0;
    const char *hint = "Enter a value (CLEAR empties it)";
    switch (settingsSelected) {
        case 0: field = currentUsername; fieldSize = sizeof(currentUsername); hint = "Username"; break;
        case 1: field = profileBirthday; fieldSize = sizeof(profileBirthday); hint = "Birthday YYYY-MM-DD or CLEAR"; break;
        case 2: field = profileBio; fieldSize = sizeof(profileBio); hint = "Profile bio or CLEAR"; break;
        case 3: field = profileContinent; fieldSize = sizeof(profileContinent); hint = "Continent, e.g. Europe"; break;
        case 4: field = profileGender; fieldSize = sizeof(profileGender); hint = "male, female, nonbinary, or CLEAR"; break;
        case 5: field = profileGameType; fieldSize = sizeof(profileGameType); hint = "RPG, Adventure, Action, Puzzle, Strategy, Simulation, Sports"; break;
        case 6: field = profileFavoriteGame; fieldSize = sizeof(profileFavoriteGame); hint = "Favorite Nintendo game"; break;
        case 7: field = profileExperience; fieldSize = sizeof(profileExperience); hint = "beginner, intermediate, advanced, expert"; break;
        case 8: field = settingsCodeDS; fieldSize = sizeof(settingsCodeDS); hint = "DS code XXXX-XXXX-XXXX or CLEAR"; break;
        case 9: field = settingsCodeWii; fieldSize = sizeof(settingsCodeWii); hint = "Wii code XXXX-XXXX-XXXX-XXXX or CLEAR"; break;
        case 10: field = settingsCodeWiiU; fieldSize = sizeof(settingsCodeWiiU); hint = "Wii U ID or CLEAR"; break;
        case 11: field = settingsCode3DS; fieldSize = sizeof(settingsCode3DS); hint = "3DS code XXXX-XXXX-XXXX or CLEAR"; break;
        case 12: field = settingsCodeSwitch; fieldSize = sizeof(settingsCodeSwitch); hint = "Switch code SW-XXXX-XXXX-XXXX or CLEAR"; break;
        case 13: field = settingsCodeSwitch2; fieldSize = sizeof(settingsCodeSwitch2); hint = "Switch 2 code SW-XXXX-XXXX-XXXX or CLEAR"; break;
        default: return;
    }
    char edited[INPUT_SIZE] = "";
    if (askTextAllowEmpty(hint, field, edited, sizeof(edited))) {
        snprintf(field, fieldSize, "%s", edited);
        setStatus("Unsaved change. Press X to save.", CYAN);
    }
}

static bool saveSettings(void)
{
    char *values[SETTINGS_FIELD_COUNT] = {
        currentUsername, profileBirthday, profileBio, profileContinent,
        profileGender, profileGameType, profileFavoriteGame, profileExperience,
        settingsCodeDS, settingsCodeWii, settingsCodeWiiU,
        settingsCode3DS, settingsCodeSwitch, settingsCodeSwitch2
    };
    char escaped[SETTINGS_FIELD_COUNT][1024];
    for (int i = 0; i < SETTINGS_FIELD_COUNT; i++) {
        if (!jsonEscape(values[i], escaped[i], sizeof(escaped[i]))) {
            setStatus("A setting is too long to save.", RED);
            return false;
        }
    }
    char body[10000];
    int n = snprintf(body, sizeof(body),
        "{\"action\":\"save\",\"username\":\"%s\",\"birthday\":\"%s\",\"bio\":\"%s\",\"continent\":\"%s\",\"gender\":\"%s\",\"game_type\":\"%s\",\"favorite_game\":\"%s\",\"experience\":\"%s\",\"friend_code_ds\":\"%s\",\"friend_code_wii\":\"%s\",\"friend_code_wiiu\":\"%s\",\"friend_code_3ds\":\"%s\",\"friend_code_switch\":\"%s\",\"friend_code_switch2\":\"%s\"}",
        escaped[0], escaped[1], escaped[2], escaped[3], escaped[4], escaped[5], escaped[6], escaped[7],
        escaped[8], escaped[9], escaped[10], escaped[11], escaped[12], escaped[13]);
    if (n < 0 || (size_t)n >= sizeof(body)) {
        setStatus("Settings request is too large.", RED);
        return false;
    }
    setStatus("Saving settings to Friendmii...", CYAN);
    Result result = sendJsonRequest(SETTINGS_URL, body, responseBuffer, sizeof(responseBuffer));
    if (R_FAILED(result) || !jsonHasSuccess(responseBuffer)) {
        char message[192] = "Settings save failed.";
        jsonGetString(responseBuffer, "message", message, sizeof(message));
        setStatus(message, RED);
        return false;
    }
    
    snprintf(profileCountry, sizeof(profileCountry), "%s", profileContinent);
    setStatus("Settings saved successfully!", GREEN);
    profileLoaded = false;
    loadSettings();
    return true;
}

static void openSelected(void)
{
    rebuildVisibleItems();

    if (selected < 0 || selected >= visibleCount)
        return;

    int item = visibleItems[selected];

    currentScreen = item;

    switch (item) {
        case MENU_HOME:
            setStatus("Welcome to Friendmii!", GREEN);
            break;

        case MENU_PROFILE:
            if (fetchProfile() == 0) {
                setStatus("Your profile is up to date.", GREEN);
            }
            break;

        case MENU_MESSAGES:
            chatOpen = false;
            if (loadConversations()) setStatus("Conversations ready. A opens a chat.", GREEN);
            break;

        case MENU_FIND:
            if (!loggedIn) setStatus("Please log in before finding players.", RED);
            else loadMatchPlayers();
            break;

        case MENU_SETTINGS:
            settingsSelected = 0;
            settingsScroll = 0;
            if (!loggedIn) setStatus("Please log in first.", RED);
            else loadSettings();
            break;

        case MENU_LOGIN:
            loginAccount();
            break;

        case MENU_REGISTER:
            registerAccount();
            break;

        case MENU_LOGOUT:
            logoutAccount();
            break;

        case MENU_FORGOT_PASSWORD:
            forgotPassword();
            break;
    }

    rebuildVisibleItems();
}

static void moveSelection(int direction)
{
    rebuildVisibleItems();

    if (visibleCount <= 0)
        return;

    selected += direction;

    if (selected < 0)
        selected = visibleCount - 1;

    if (selected >= visibleCount)
        selected = 0;
}

static void loadFavicon(void)
{
    faviconSheet = C2D_SpriteSheetLoad(
        "romfs:/favicon.t3x"
    );

    if (faviconSheet) {
        faviconImage =
            C2D_SpriteSheetGetImage(faviconSheet, 0);

        faviconLoaded = true;
    } else {
        faviconLoaded = false;
    }
}

static void drawBackground(void)
{
    if (!bgLoaded)
        return;

    C2D_DrawImageAt(bgImage, 0.0f, 0.0f, 0.0f, NULL,
                    400.0f / bgImage.tex->width,
                    240.0f / bgImage.tex->height);
}

static void drawFavicon(float x, float y, float scale);

static void drawFavicon(float x, float y, float scale)
{
    if (!faviconLoaded)
        return;

    C2D_DrawImageAt(
        faviconImage,
        x,
        y,
        0.5f,
        NULL,
        scale,
        scale
    );
}

static void testFriendmiiConnection(void)
{
    httpcContext context;
    Result result;
    u32 statusCode = 0;
    u32 downloadSize = 0;

    char buffer[1024] = {0};

    setStatus("Testing Friendmii connection...", BLUE);


    result = httpcOpenContext(
        &context,
        HTTPC_METHOD_GET,
        "https://friendmii.cc/ping3.php",
        1
    );

    if (R_FAILED(result))
    {
        setStatus("Could not open connection.", RED);
        return;
    }

    result = httpcBeginRequest(&context);

    if (R_FAILED(result))
    {
        httpcCloseContext(&context);
        setStatus("Request failed.", RED);
        return;
    }

    result = httpcGetResponseStatusCode(&context, &statusCode);

    if (R_FAILED(result))
    {
        httpcCloseContext(&context);
        setStatus("Could not get HTTP status.", RED);
        return;
    }

    result = httpcGetDownloadSizeState(
        &context,
        NULL,
        &downloadSize
    );

    if (R_FAILED(result) || downloadSize == 0 || downloadSize >= sizeof(buffer))
    {
        httpcCloseContext(&context);
        setStatus("Invalid response size.", RED);
        return;
    }

    result = httpcReceiveData(
        &context,
        (u8 *)buffer,
        downloadSize
    );

    httpcCloseContext(&context);


    if (R_FAILED(result))
    {
        setStatus("Could not receive data.", RED);
        return;
    }

    buffer[downloadSize] = '\0';

    if (statusCode == 200)
    {
        setStatus("Friendmii connection OK!", GREEN);
    }
    else
    {
        setStatus("Friendmii HTTP response error.", RED);
    }
}

int main(void)
{
    gfxInitDefault();
    romfsInit();

    loadBackground();

     void *socBuffer = memalign(0x1000, 0x100000);

if (!socBuffer || R_FAILED(socInit((u32 *)socBuffer, 0x100000))) {
    free(socBuffer);
    gfxExit();
    romfsExit();
    return 1;
}

if (R_FAILED(httpcInit(0))) {
    socExit();
    free(socBuffer);
    gfxExit();
    romfsExit();
    return 1;
}

if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
    httpcExit();
    socExit();
    free(socBuffer);
    gfxExit();
    romfsExit();
    return 1;
}

    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    bottomTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    homeSheet = C2D_SpriteSheetLoad("romfs:/home.t3x");

    if (homeSheet) {
        homeIcon = C2D_SpriteSheetGetImage(homeSheet, 0);
        homeIconLoaded = true;
    }

    ProfileSheet = C2D_SpriteSheetLoad("romfs:/profile.t3x");

    if (ProfileSheet) {
        ProfileIcon = C2D_SpriteSheetGetImage(ProfileSheet, 0);
        ProfileIconLoaded = true;
    }   

    PowerSheet = C2D_SpriteSheetLoad("romfs:/power.t3x");

    if (PowerSheet) {
        PowerIcon = C2D_SpriteSheetGetImage(PowerSheet, 0);
        PowerIconLoaded = true;
}

    LoginSheet = C2D_SpriteSheetLoad("romfs:/login.t3x");

    if (LoginSheet) {
        LoginIcon = C2D_SpriteSheetGetImage(LoginSheet, 0);
        LoginIconLoaded = true;
    }

    RegisterSheet = C2D_SpriteSheetLoad("romfs:/register.t3x");

    if (RegisterSheet) {
        RegisterIcon = C2D_SpriteSheetGetImage(RegisterSheet, 0);
        RegisterIconLoaded = true;
    }


    ForgotSheet = C2D_SpriteSheetLoad("romfs:/question.t3x");

    if (ForgotSheet) {
        ForgotIcon = C2D_SpriteSheetGetImage(ForgotSheet, 0);
        ForgotIconLoaded = true;
    }

    textBuffer = C2D_TextBufNew(4096);
    loadFavicon();
    loadMessagesIcon();
    loadSettingsIcon();
    loadFindIcon();

    if (!topTarget || !bottomTarget || !textBuffer) {
        if (textBuffer)
            C2D_TextBufDelete(textBuffer);

        C2D_Fini();
        C3D_Fini();
        romfsExit();
        gfxExit();
        return 1;
    }

    rebuildVisibleItems();
    testFriendmiiConnection();

    while (aptMainLoop()) {
        hidScanInput();

      
        u32 keys = hidKeysDown();
        if (loggedIn) {
            onlineHeartbeatFrames++;
            if (onlineHeartbeatFrames >= 3600) {
                onlineHeartbeatFrames = 0;
                sendOnlineHeartbeat();
            }

            messagePollFrames++;
            if (messagePollFrames >= 1800) {
                messagePollFrames = 0;
                if (currentScreen == MENU_MESSAGES && !chatOpen)
                    loadConversations();
                else
                    refreshUnreadCount();
            }
        } else {
            onlineHeartbeatFrames = 0;
            messagePollFrames = 0;
            totalUnreadCount = 0;
        }

        if (keys & KEY_START)
            break;

        if (currentScreen == MENU_SETTINGS && loggedIn) {
            if (keys & KEY_DOWN) {
                if (settingsSelected + 1 < SETTINGS_FIELD_COUNT) settingsSelected++;
                if (settingsSelected >= settingsScroll + 7) settingsScroll = settingsSelected - 6;
            }
            if (keys & KEY_UP) {
                if (settingsSelected > 0) settingsSelected--;
                if (settingsSelected < settingsScroll) settingsScroll = settingsSelected;
            }
            if (keys & KEY_A) editSettingsField();
            if (keys & KEY_X) saveSettings();
            if (keys & KEY_Y) loadSettings();
            if (keys & KEY_B) {
                currentScreen = MENU_HOME;
                selected = 0;
                setStatus("Back to Home.", GREEN);
            }
        } else if (currentScreen == MENU_FIND && loggedIn) {
            if (!matchDetailsOpen && (keys & KEY_DOWN)) { if (matchPlayerSelected + 1 < matchPlayerCount) matchPlayerSelected++; }
            if (!matchDetailsOpen && (keys & KEY_UP)) { if (matchPlayerSelected > 0) matchPlayerSelected--; }
            if (!matchDetailsOpen && (keys & KEY_Y)) loadMatchPlayers();
            if (matchDetailsOpen && (keys & KEY_Y)) toggleViewedProfileLike();
            if ((keys & KEY_X) && !matchDetailsOpen) showSelectedPlayerDetails();
            if (matchDetailsOpen && (keys & KEY_RIGHT)) viewedProfilePage = 1;
            if (matchDetailsOpen && (keys & KEY_LEFT)) viewedProfilePage = 0;
            if (keys & KEY_SELECT && !matchDetailsOpen) editMatchFilter();
            if (keys & KEY_L) { matchFilterSelected = (matchFilterSelected + MATCH_FILTER_COUNT - 1) % MATCH_FILTER_COUNT; }
            if (keys & KEY_R) { matchFilterSelected = (matchFilterSelected + 1) % MATCH_FILTER_COUNT; }
            if (keys & KEY_A) {
                if (!matchDetailsOpen) requestSelectedPlayer();
            }
            if (keys & KEY_B) {
                if (matchDetailsOpen) { matchDetailsOpen = false; setStatus("Player list.", GREEN); }
                else { currentScreen = MENU_HOME; selected = 0; setStatus("Back to Home.", GREEN); }
            }
        } else if (currentScreen == MENU_MESSAGES && loggedIn) {
            if (!chatOpen) {
                if (keys & KEY_DOWN) { if (conversationSelected + 1 < conversationCount) conversationSelected++; }
                if (keys & KEY_UP) { if (conversationSelected > 0) conversationSelected--; }
                if (keys & KEY_Y) loadConversations();
                if ((keys & KEY_A) && conversationCount > 0) {
                    activeConversationUserId = conversations[conversationSelected].userId;
                    snprintf(activeConversationUsername, sizeof(activeConversationUsername), "%s", conversations[conversationSelected].username);
                    snprintf(activeConversationAvatarUrl, sizeof(activeConversationAvatarUrl), "%s", conversations[conversationSelected].avatarUrl);
                    
                   
                    cacheListAvatar(0, activeConversationAvatarUrl);

                    chatOpen = true;
                    chatMessageSelected = 0;
                    loadChatHistory(activeConversationUserId);
                }
            } else {
                int firstVisibleMessage = chatMessageCount > 5 ? chatMessageCount - 5 : 0;
                if ((keys & KEY_DOWN) && chatMessageSelected + 1 < chatMessageCount) chatMessageSelected++;
                if ((keys & KEY_UP) && chatMessageSelected > firstVisibleMessage) chatMessageSelected--;
                if (keys & KEY_Y) loadChatHistory(activeConversationUserId);
                if (keys & KEY_X) sendChatMessage();
                if (keys & KEY_L) editSelectedChatMessage();
                if (keys & KEY_R) deleteSelectedChatMessage();
            }
            if (keys & KEY_B) {
                if (chatOpen) { chatOpen = false; loadConversations(); }
                else { currentScreen = MENU_HOME; selected = 0; setStatus("Back to Home.", GREEN); }
            }
        } else if (currentScreen != MENU_SETTINGS) {
            if (keys & KEY_DOWN) moveSelection(1);
            if (keys & KEY_UP) moveSelection(-1);
        }

        if ((keys & KEY_RIGHT) && currentScreen == MENU_PROFILE && profileLoaded) {
            profilePage = (profilePage + 1) % 3;
        } else if (keys & KEY_RIGHT && currentScreen != MENU_FIND && currentScreen != MENU_SETTINGS) {
            moveSelection(1);
        }

        if ((keys & KEY_LEFT) && currentScreen == MENU_PROFILE && profileLoaded) {
            profilePage = (profilePage + 2) % 3;
        } else if ((keys & KEY_LEFT) && currentScreen != MENU_FIND && currentScreen != MENU_SETTINGS) {
            moveSelection(-1);
        }

        if ((keys & KEY_A) && currentScreen != MENU_SETTINGS && !(currentScreen == MENU_MESSAGES && loggedIn) && !(currentScreen == MENU_FIND && loggedIn))
            openSelected();

        if ((keys & KEY_B) && currentScreen != MENU_SETTINGS && !(currentScreen == MENU_MESSAGES && loggedIn) && !(currentScreen == MENU_FIND && loggedIn)) {
            if (loggedIn) {
                currentScreen = MENU_HOME;
                selected = 0;
                setStatus("Back to Home.", GREEN);
            } else {
                currentScreen = MENU_LOGIN;
                selected = 0;
                setStatus("Choose Login or Register.", MUTED);
            }

            rebuildVisibleItems();
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        drawTop();
        drawBottom();

        C3D_FrameEnd(0);
    }

    memset(sessionToken, 0, sizeof(sessionToken));
    unloadListAvatars();
    unloadProfileAvatar();

    C2D_TextBufDelete(textBuffer);
    if (faviconSheet) {
    C2D_SpriteSheetFree(faviconSheet);
    faviconSheet = NULL;
    faviconLoaded = false;
}
    C2D_Fini();
    C3D_Fini();

    if (bgSheet)
    C2D_SpriteSheetFree(bgSheet);

    if (findSheet)
{
    C2D_SpriteSheetFree(findSheet);
    findSheet = NULL;
    findLoaded = false;
}

if (homeSheet) {
    C2D_SpriteSheetFree(homeSheet);
    homeSheet = NULL;
}

if (ProfileSheet) {
    C2D_SpriteSheetFree(ProfileSheet);
    ProfileSheet = NULL;
}

if (PowerSheet) {
    C2D_SpriteSheetFree(PowerSheet);
    PowerSheet = NULL;
}

if (LoginSheet) {
    C2D_SpriteSheetFree(LoginSheet);
    LoginSheet = NULL;
}

if (RegisterSheet) {
    C2D_SpriteSheetFree(RegisterSheet);
    RegisterSheet = NULL;
}

if (ForgotSheet) {
    C2D_SpriteSheetFree(ForgotSheet);
    ForgotSheet = NULL;
}

    curl_global_cleanup();  
    socExit();
    free(socBuffer);
    httpcExit();
    romfsExit();
    gfxExit();

    return 0;
}