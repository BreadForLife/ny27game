#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#endif
#include <enet/enet.h>
#include <raylib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

#define wrldh 12000
#define wrldw 12000
#define plh 160
#define plw 70
#define speed 5
#define househ 350
#define housew 500

int winh,winw;
typedef struct {
	float x,y,m;
} Point;
Point d = {1,1,1};

static unsigned int rng;
unsigned int seed;
typedef enum {mashmgame,barmgame,butmgame} minigametype;

typedef struct {
	int x,y;
} xy;
typedef struct {
	int x,y;
	int looted;
	minigametype minigame;
} house;
typedef struct{
	int x,y,xx,yy;
} Area;

typedef struct {
	int x,y,tdx,tdy;
	int presents;
	char team;
} Player;

xy cam;
Player players[4];
house houses[144];

typedef struct{
	minigametype type;
	int house;
	float time;
	int fails,score;
	union {
		struct{float pos, block; int dir;} bar;
		struct{float fill;} mash;
		struct{int cur;float timep;}but;
	} data;
} minigame;
minigame mini;
Texture2D nameboxb,thebox,block,barmini,barminimash,barminimashf;
Font font;

typedef struct{
	int x,y,w,h;
	Texture2D tex;
} Button;
Button hostandjoinb,joinb,readyb,startb,againb;
Sound click;

char names[4][17];
int nme;
int teamsantacount, teamgrinchcount;
char ipstr[21];
float gametime;
char win[12];

enum GAMESTATE {mainmenu,join,lobby,game,minigamestate,endmenu};
enum GAMESTATE gamestate = mainmenu;

ENetHost *net = NULL;
ENetPeer *peer = NULL;
int port=20127;
int active[4]={1,0,0,0};
int ready[4]={0,0,0,0};
int worder[4]={0,0,0,0};

typedef struct {
	uint8_t type,id;
} assignpacket;
typedef struct {
	uint8_t type,id;
} disconnectpacket;
typedef struct {
	uint8_t type;
	char name[17];
} namepackethost;
typedef struct {
	uint8_t type,id;
	char name[17];
} namepacket;
typedef struct {
	uint8_t type, id;
	Player player;
} playerpacket;
typedef struct {
	uint8_t type;
	char idt[4];
	unsigned int seed;
} startpacket;

void updatenet(void);
void update(void);
void init(void);
int randseeded(int, int);
void generatehouses(unsigned int);
void updateanddrawui(void);

//collisions
int overlapspawn(house h){
	return h.x+housew>5750 && h.x<6250 && h.y+househ>5900 && h.y<6100;
}
int overlaps(Area a, house b){
	return a.xx>b.x && a.x<b.x+housew && a.yy>b.y && a.y<b.y+househ;
}
int inarea(Area a,house h){
	return h.x>=a.x+100 && h.x+housew<=a.xx-100 && h.y>=a.y+100 && h.y+househ<=a.yy-100;
}

void drawplayer(Texture2D texred, Texture2D texblue, Player pl){
	Rectangle src = {16,0,14,32};
	if(pl.tdy==-1 && pl.tdx==-1){
		src = (Rectangle){32,0,14,32};
	}else if(pl.tdy==1 && pl.tdx==-1){
		src = (Rectangle){0,0,14,32};
	}else if(pl.tdy==-1 && pl.tdx==1){
		src = (Rectangle){48,0,14,32};
	}
	Rectangle dst = {pl.x-cam.x, pl.y-cam.y, plw, plh};
	if(pl.team=='r') DrawTexturePro(texred, src, dst,(Vector2){0, 0}, 0.0f, WHITE);
	else if(pl.team=='b') DrawTexturePro(texblue, src, dst,(Vector2){0, 0}, 0.0f, WHITE);
}
void drawbutton(Button *b){
	Rectangle dst={b->x*d.x,b->y*d.y,b->w*d.m,b->h*d.m};
	int over = CheckCollisionPointRec(GetMousePosition(), dst);
	int down = over && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

	if(down){
		dst.x+=dst.width*0.035f;
		dst.y+=dst.height*0.035f;
		dst.width *= 0.93f;
		dst.height*= 0.93f;
	}
	Rectangle src={0,0,b->tex.width,b->tex.height};
	Color tint = down ? GRAY : over ? WHITE : (Color){225,225,225,225};
	DrawTexturePro(b->tex, src, dst, (Vector2){ 0 }, 0.0f, tint);
}

void initminigame(){
	if(mini.type==barmgame){
		mini.data.bar.pos=0;
		mini.data.bar.dir=1;
		mini.data.bar.block=GetRandomValue(20, 630);
		mini.time=3;
		mini.fails=0;
	}else if(mini.type==mashmgame){
		mini.data.mash.fill=0;
		mini.time=10.0f;
	}else if(mini.type==butmgame){
		mini.data.but.cur=GetRandomValue(KEY_A, KEY_Z);
		mini.time=6.0f;
		mini.fails=0;
		mini.data.but.timep=2.0f;
	}
}
int updateminigame(){
	if(mini.type==barmgame){
		mini.data.bar.pos+=5.0f*mini.data.bar.dir;
		if(mini.data.bar.pos>=700 || mini.data.bar.pos<=0) mini.data.bar.dir*=-1;
		if(IsKeyPressed(KEY_SPACE) && mini.data.bar.pos>=mini.data.bar.block && mini.data.bar.pos+4<=mini.data.bar.block+50){
			mini.data.bar.block=GetRandomValue(20, 630);
			mini.time--;
		} else if(IsKeyPressed(KEY_SPACE)) mini.fails++;
		if(mini.time==0) return 1;
		else if(mini.fails>=7) return -1;
		else return 0;
	} else if(mini.type==mashmgame){
		mini.time-=GetFrameTime();
		if(IsKeyPressed(KEY_SPACE)) mini.data.mash.fill+=60;
		mini.data.mash.fill -= 150.0f * GetFrameTime();
		if(mini.data.mash.fill<=0) mini.data.mash.fill=0;
		if(mini.time<=0) return -1;
		if(mini.data.mash.fill>=700) return 1;
		return 0;
	}else if(mini.type==butmgame){
		mini.time-=GetFrameTime();
		mini.data.but.timep-=GetFrameTime();
		int prkey = GetKeyPressed();
		if(prkey!=0 && prkey>=KEY_A && prkey<=KEY_Z){
			if(prkey!=mini.data.but.cur){
				mini.fails+=1;
			}else{
				mini.score+=1;
			}
			mini.data.but.timep=1.0f;
			mini.data.but.cur=GetRandomValue(KEY_A, KEY_Z);
		}
		if(mini.data.but.timep<=0.0f) {
			mini.fails+=1;
			mini.data.but.timep=1.0f;
			mini.data.but.cur=GetRandomValue(KEY_A, KEY_Z);
		}
		if(mini.score>=3){
			return 1;
		} else if(mini.fails>=5 || mini.time<=0.0f){
			return -1;
		}
		return 0;
	}
	return -1;
}
void drawminigame(){
	DrawTexturePro(nameboxb, (Rectangle){0,0,72,43}, (Rectangle){530*d.x,80*d.y,864*d.m,516*d.m}, (Vector2){0,0}, 0, WHITE);
	if(mini.type==barmgame){
		DrawTextEx(font, TextFormat("Score: %.0f/3",(mini.time-3)*-1), (Vector2){580*d.x,200*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTextEx(font, TextFormat("Fails: %d/7",mini.fails), (Vector2){580*d.x,400*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTexturePro(barmini, (Rectangle){0,0,70,8}, (Rectangle){610*d.x,700*d.y,700*d.m,80*d.m}, (Vector2){0,0}, 0, (Color){178,139,98,255});
		DrawTexturePro(block, (Rectangle){0,0,5,6}, (Rectangle){(610+mini.data.bar.block)*d.x, 710*d.y, 50*d.m,60*d.m}, (Vector2){0,0}, 0, WHITE);
		DrawRectangle((610+mini.data.bar.pos)*d.x, 680*d.y, 4*d.m, 120*d.m, BLACK);
	}else if(mini.type==mashmgame){
		DrawTextEx(font, TextFormat("Time left: %.0f",mini.time), (Vector2){580*d.x,200*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTextEx(font, TextFormat("Fill: %.0f%%",mini.data.mash.fill/700.0f*100.0f), (Vector2){580*d.x,400*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTexturePro(barminimash, (Rectangle){0,0,70,10}, (Rectangle){610*d.x,700*d.y,700*d.m,100*d.m}, (Vector2){0,0}, 0, WHITE);
		DrawTexturePro(barminimashf, (Rectangle){0,0,70*(mini.data.mash.fill/700.0f),10}, (Rectangle){610*d.x,700*d.y,700*(mini.data.mash.fill/700.0f)*d.m,100*d.m}, (Vector2){0,0}, 0, WHITE);
	}else if(mini.type==butmgame){
		DrawTextEx(font, TextFormat("Time left: %.0f",mini.time), (Vector2){580*d.x,180*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTextEx(font, TextFormat("Score: %d/3",mini.score), (Vector2){580*d.x,330*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTextEx(font, TextFormat("Fails: %d/5",mini.fails), (Vector2){580*d.x,480*d.y}, 8*12*d.m, 0, (Color){178,139,98,255});
		DrawTexturePro(thebox, (Rectangle){0,0,13,17}, (Rectangle){880*d.x,780*d.y,13*12*d.m,17*12*d.m}, (Vector2){0,0}, 0, WHITE);
		DrawTextEx(font, TextFormat("%c",mini.data.but.cur), (Vector2){920*d.x,840*d.y}, 12*12*d.m, 0, WHITE);
	}
}

void sort(house hs[], int n){
	for(int i = 1; i<n;i++){
		house key = hs[i];
		int j = i-1;
		while(j>=0 && hs[j].y>=key.y){
			hs[j+1]=hs[j];
			j--;
		}
		hs[j+1]=key;
	}
}

int main(void){
	SetConfigFlags(FLAG_BORDERLESS_WINDOWED_MODE);
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
	ChangeDirectory(GetApplicationDirectory());
	InitWindow(winw, winh, "New Year 2027 Project");
	SetExitKey(KEY_NULL);
	InitAudioDevice();
	font = LoadFont("itchixel.ttf");
	Texture2D wall = LoadTexture("assets/thewall.png");
	Texture2D wallse = LoadTexture("assets/thewallse.png");
	Texture2D window = LoadTexture("assets/thewindow.png");
	hostandjoinb = (Button){1100,140,48*12,27*12,LoadTexture("assets/hostandjoin.png")};
	Texture2D namesign = LoadTexture("assets/thenamesign.png");
	Texture2D namebox = LoadTexture("assets/thenamebox.png");
	nameboxb = LoadTexture("assets/thenamebox2.png");
	readyb = (Button){1020,650,41*12,11*12,LoadTexture("assets/ready.png")};
	startb = (Button){1020,820,42*12,11*12,LoadTexture("assets/start.png")};
	Texture2D ip = LoadTexture("assets/ip.png");
	thebox = LoadTexture("assets/thebox.png");
	joinb = (Button){1045,700,33*12,11*12,LoadTexture("assets/join.png")};
	Texture2D readyp = LoadTexture("assets/readypoint.png");
	againb = (Button){0,923,141*12,11*12,LoadTexture("assets/again.png")};
	click = LoadSound("assets/click.wav");

	Texture2D grinchred = LoadTexture("assets/grinch.png");
	Texture2D grinchblue = LoadTexture("assets/grinchblue.png");
	Texture2D snow = LoadTexture("assets/snow.png");
	Texture2D present = LoadTexture("assets/present.png");
	Texture2D clockbox = LoadTexture("assets/theclockbox.png");
	Texture2D house = LoadTexture("assets/housetodo.png");

	block = LoadTexture("assets/block.png");
	barmini = LoadTexture("assets/barmini.png");
	barminimash = LoadTexture("assets/barminimash.png");
	barminimashf = LoadTexture("assets/barminimashf.png");
	Sound complete = LoadSound("assets/complete.wav");
	Sound fail = LoadSound("assets/fail.wav");
	Music bgm = LoadMusicStream("assets/bgm.ogg");
	bgm.looping=1;
	PlayMusicStream(bgm);

	SetTargetFPS(60);
	while(!WindowShouldClose()){
		if(IsWindowResized()){
			winh=GetScreenHeight();
			winw=GetScreenWidth();
			d.x=(float)winw/1920.0f;
			d.y=(float)winh/1080.0f;
			d.m=fminf(d.x, d.y);
		}
		updatenet();
		BeginDrawing();
		ClearBackground(BLACK);
		updateanddrawui();
		if(gamestate!=game || gamestate!=minigamestate || gamestate!=endmenu){
			DrawTextureEx(wall, (Vector2){0,0}, 0, 12*d.m, WHITE);
			DrawTextureEx(window, (Vector2){90*d.x,160*d.y}, 0, 12*d.m, WHITE);
		}
		switch(gamestate){
			case mainmenu:{
				drawbutton(&hostandjoinb);
				DrawTextureEx(namesign, (Vector2){800*d.x,300*d.y}, 0, 12*d.m, WHITE);
				DrawTextureEx(namebox, (Vector2){900*d.x,750*d.y}, 0, 12*d.m, WHITE);
				DrawTextEx(font, names[0], (Vector2){960*d.x,785*d.y}, 8*8*d.m, 0, (Color){178,139,98,255});
				break;
			}
			case lobby:{
				DrawTextureEx(nameboxb, (Vector2){840*d.x,80*d.y}, 0, 12*d.m, WHITE);
				drawbutton(&readyb);
				if(!nme){
					drawbutton(&startb);
				}
				DrawTextEx(font, names[0], (Vector2){930*d.m,170*d.m}, 8*12*d.m, 0, (Color){178,139,98,255});
				DrawTextEx(font, names[1], (Vector2){930*d.m,275*d.m}, 8*12*d.m, 0, (Color){178,139,98,255});
				DrawTextEx(font, names[2], (Vector2){930*d.m,380*d.m}, 8*12*d.m, 0, (Color){178,139,98,255});
				DrawTextEx(font, names[3], (Vector2){930*d.m,485*d.m}, 8*12*d.m, 0, (Color){178,139,98,255});
				for(int i = 0;i<4;i++){
					if(active[i] && ready[i]) DrawTextureEx(readyp, (Vector2){870*d.m,(190+105*i)*d.m}, 0, 12*d.m, WHITE);
				}
				break;
			}
			case join:{
				DrawTextureEx(ip, (Vector2){1160*d.x,100*d.y}, 0, 12*d.m, WHITE);
				DrawTextureEx(namebox, (Vector2){900*d.x,500*d.y}, 0, 12*d.m, WHITE);
				DrawTextEx(font, ipstr, (Vector2){960*d.x,535*d.y}, 8*8*d.m, 0, (Color){178,139,98,255});
				drawbutton(&joinb);
				break;
			}
			case game:{
				UpdateMusicStream(bgm);
				int sx=0-cam.x%320;
				int sy=0-cam.y%320;
				for(int i = 0;i<7;i++){
					for(int j = 0;j<5;j++){
						DrawTexturePro(snow, (Rectangle){0,0,64,64}, (Rectangle){sx+320*i,sy+320*j,320,320}, (Vector2){0,0}, 0, WHITE);
					}
				}
				update();
				int playercount = active[0]+active[1]+active[2]+active[3];
				int order[4];
				for(int i = 0; i<playercount;i++){
					int j = i;
					while(j>0 && players[order[j-1]].y>=players[i].y){
						order[j]=order[j-1];
						j--;
					}
					order[j]=i;
				}
				int next = 0;
				for(int i = 0;i<144;i++){
					while(next<playercount && players[order[next]].y+plh<houses[i].y+330){
						drawplayer(grinchred,grinchblue,players[order[next++]]);
					}
					if(houses[i].x+housew>=cam.x && houses[i].y+househ>=cam.y && houses[i].x<=cam.x+winw && houses[i].y<=cam.y+winh){
						DrawTexturePro(house, (Rectangle){0,0,100,70}, (Rectangle){houses[i].x-cam.x, houses[i].y-cam.y, housew,househ}, (Vector2){0, 0}, 0.0f, houses[i].looted?GRAY:WHITE);
					}
				}
				while(next<playercount){
					drawplayer(grinchred,grinchblue,players[order[next++]]);
				}
				char presentcount[4];
				snprintf(presentcount, 4, "%d", players[nme].presents);
				DrawTexturePro(present, (Rectangle){0,0,26,26}, (Rectangle){winw-200,40,52,52}, (Vector2){0, 0}, 0.0f, WHITE);
				DrawTextEx(font, presentcount, (Vector2){winw-140,40}, 8*7, 0, ((Color){178,139,98,255}));
				DrawTexturePro(clockbox, (Rectangle){0,0,31,20}, (Rectangle){870*d.x,5,186,120}, (Vector2){0,0}, 0, WHITE);
				gametime-=GetFrameTime();
				teamsantacount=teamgrinchcount=0;
				int cr=0,cb=0;
				for(int i=0;i<4;i++){
					if(players[i].team=='r') {teamsantacount+=players[i].presents;cr++;}
					else if(players[i].team=='b') {teamgrinchcount+=players[i].presents;cb++;}
				}
				if(active[0]+active[1]+active[2]+active[3]==3){
					if(cr==1) teamsantacount*=2;
					else if(cb==1) teamgrinchcount*=2;
				}
				DrawTextEx(font, TextFormat("%02d : %02d",(int)gametime/60,(int)gametime%60), (Vector2){915*d.x,50}, 8*5, 0, WHITE);
				DrawTextEx(font, TextFormat("%d - %d",teamsantacount,teamgrinchcount), (Vector2){930*d.x,90}, 8*4, 0, ((Color){178,139,98,255}));
				break;
			}
			case minigamestate:{
				UpdateMusicStream(bgm);
				gametime-=GetFrameTime();
				int result;
				if((result = updateminigame())){
					houses[mini.house].looted=1;
					if(result>0){players[nme].presents++;PlaySound(complete);}
					else if(result<0) PlaySound(fail);
					gamestate=game;
				}
				DrawTextureEx(wall, (Vector2){0,0}, 0, 12*d.m, WHITE);
				drawminigame();
				break;
			}
			case endmenu:{
				DrawTextureEx(wallse, (Vector2){0,0}, 0, 12*d.m, WHITE);
				DrawTextEx(font, win, (Vector2){350*d.x,40*d.y}, 200*d.m, 0,(Color){9,18,71,255});
				for(int i=0;i<4;i++){
					if(worder[i]<0) continue;
					int y = i<2 ? 300+125*i : 700+125*(i-2);
					DrawTextEx(font, names[worder[i]], (Vector2){320,y}, 100, 0,(Color){178,139,98,255});
					DrawTextEx(font, TextFormat("%d",players[worder[i]].presents), (Vector2){820,y}, 100, 0,(Color){178,139,98,255});
				}
				if(!nme) drawbutton(&againb);
			}
		}
		EndDrawing();
	}
	UnloadMusicStream(bgm);
	UnloadTexture(grinchred);
	UnloadSound(click);
	CloseAudioDevice();
	if (peer != NULL) {
		enet_peer_disconnect_now(peer, 0);
		enet_host_flush(net);
	}
	enet_host_destroy(net);
    enet_deinitialize();
	CloseWindow();
	return 0;
}
void initlobby(){
	gamestate=lobby;
	enet_initialize();
	if(nme){
		char *colon = strchr(ipstr, ':');
		if(colon!=NULL){
			*colon = '\0';
			port=atoi(colon+1);
		}
	}

	ENetAddress address = {0};
	address.port=port;
	if(!nme){
		address.host=ENET_HOST_ANY;
		net = enet_host_create(&address, 3, 2, 0, 0);
	}else{
		net=enet_host_create(NULL, 1, 2, 0, 0);
		enet_address_set_host(&address, ipstr);
		peer = enet_host_connect(net, &address, 2, 0);
	}
}
void backtolobby(){
	memset(ready,0,sizeof(ready));
	gamestate=lobby;
}
void updatenet(){
	if(!net) return;
	ENetEvent event;
	while(enet_host_service(net, &event, 0)>0){
		peer=event.peer;
		if(event.type==ENET_EVENT_TYPE_CONNECT){
			if(!nme){
				if(gamestate==game || gamestate==minigamestate || gamestate==endmenu){
					enet_peer_disconnect(peer, 1);
				}else{
					int id = (int)(event.peer - net->peers) + 1;
					active[id]=1;
					assignpacket pack = {2,id};
					ENetPacket *p = enet_packet_create(&pack, sizeof(pack), ENET_PACKET_FLAG_RELIABLE);
					if (enet_peer_send(peer, 0, p) != 0) enet_packet_destroy(p);
					printf("%d %s",id,"connected");
				}
			} else {
				namepackethost pack = {3};
				strncpy(pack.name,names[0], 16);
				ENetPacket *p = enet_packet_create(&pack, sizeof(pack), ENET_PACKET_FLAG_RELIABLE);
				if (enet_peer_send(peer, 0, p) != 0) enet_packet_destroy(p);
			}
		}else if(event.type==ENET_EVENT_TYPE_RECEIVE){
			if(event.packet->dataLength>=sizeof(uint8_t)){
				uint8_t ptype = event.packet->data[0];
				if(ptype==1){
					playerpacket playerpack;
					memcpy(&playerpack, event.packet->data, sizeof(playerpacket));
					if(playerpack.id!=nme){
						players[playerpack.id]=playerpack.player;
					}
				}else if(ptype==2 && event.packet->dataLength==sizeof(assignpacket)){
					assignpacket dataid;
					memcpy(&dataid, event.packet->data, sizeof(assignpacket));
					nme=dataid.id;
				}else if (ptype==3 && event.packet->dataLength==sizeof(namepackethost)){
					int id = (int)(peer - net->peers) + 1;
					namepackethost dataname;
					memcpy(&dataname, event.packet->data, sizeof(namepackethost));
					strncpy(names[id], dataname.name, 16);
					names[id][16]='\0';
					for (int i = 0; i < 4; i++) {
    					if (!active[i]) continue;
						namepacket namepack = {4,i,""};
						strncpy(namepack.name, names[i], sizeof(names[i]));
						enet_host_broadcast(net, 0, enet_packet_create(&namepack, sizeof(namepack),ENET_PACKET_FLAG_RELIABLE));
					}
				}else if (ptype==4 && event.packet->dataLength==sizeof(namepacket)){
					namepacket dataname;
					memcpy(&dataname, event.packet->data, sizeof(namepacket));
					strncpy(names[dataname.id], dataname.name, 16);
					names[dataname.id][16]='\0';
					active[dataname.id]=1;
				}else if (ptype==5 && event.packet->dataLength==sizeof(disconnectpacket)){
					disconnectpacket datadis;
					memcpy(&datadis, event.packet->data, sizeof(disconnectpacket));
					names[datadis.id][0]='\0';
					active[datadis.id]=0;
					players[datadis.id]=(Player){};
				}else if (ptype==6 && event.packet->dataLength==sizeof(startpacket)){
					startpacket datastart;
					memcpy(&datastart, event.packet->data, sizeof(startpacket));
					for (int i = 0; i < 4; i++) {
    					if (!active[i]) continue;
						players[i].team=datastart.idt[i];
					}
					seed=datastart.seed;
					init();
				}else if (ptype==7 && event.packet->dataLength==sizeof(xy)){
					//ready up
					xy imready;
					memcpy(&imready, event.packet->data, sizeof(xy));
					ready[imready.y]=1;
					if(!nme){
						enet_host_broadcast(net, 0, enet_packet_create(&imready, sizeof(imready),ENET_PACKET_FLAG_RELIABLE));
					}
				}else if(ptype==8 && nme!=0){
					backtolobby();
				}
			}
			enet_packet_destroy(event.packet);
		}else if(event.type==ENET_EVENT_TYPE_DISCONNECT && !nme){
			int id = (int)(event.peer - net->peers) + 1;
			names[id][0]='\0';
			active[id]=0;
			ready[id]=0;
			players[id]=(Player){0};
			disconnectpacket dispack = {5,id};
			enet_host_broadcast(net, 0, enet_packet_create(&dispack, sizeof(dispack),ENET_PACKET_FLAG_RELIABLE));
			printf("%d %s",id,"disconnected");
		}
	}
	if(gamestate==game || gamestate==minigamestate || gamestate==endmenu){
		if(nme!=0){
			playerpacket pack = {1,nme,players[nme]};
			ENetPacket *p = enet_packet_create(&pack, sizeof(pack), 0);
			if (enet_peer_send(peer, 0, p) != 0) enet_packet_destroy(p);
		}else{
			for (int i = 0; i < 4; i++) {
				if (!active[i]) continue;		
				playerpacket pack = {1,i,players[i]};
			enet_host_broadcast(net, 0, enet_packet_create(&pack, sizeof(pack),0));
		}
	}
}
}

void gameoverevaluate(){
	memset(worder, -1, sizeof(worder));
	teamsantacount=teamgrinchcount=0;
	int cr=0,cb=0;
	for(int i=0;i<4;i++){
		if(!active) continue;
		if(players[i].team=='r') {worder[0+cr]=i;teamsantacount+=players[i].presents;cr++;}
		else if(players[i].team=='b') {worder[2+cb]=i;teamgrinchcount+=players[i].presents;cb++;}
	}
	if(active[0]+active[1]+active[2]+active[3]==3){
		if(cr==1) teamsantacount*=2;
		else if(cb==1) teamgrinchcount*=2;
	}
	if(teamsantacount>teamgrinchcount) strcpy(win, "Santa Won!");
	else if(teamgrinchcount>teamsantacount) strcpy(win, "Grinch Won!");
	else strcpy(win, "Draw!");
}

void init(){
	winh=GetScreenHeight();
	winw=GetScreenWidth();
	cam = (xy){6000-winw/2,winh/2};
	generatehouses(seed);
	gamestate=game;
	int cr = 0, cb = 0;
	for(int i = 0;i<4;i++){
		if(active[i]){
			players[i].presents=0;
			players[i].tdx=players[i].tdy=0;
			if(players[i].team=='r') {
				cr++;
				players[i].x=5780+100*(cr-1);
				players[i].y=6140;
			}
			if(players[i].team=='b') {
				cb++;
				players[i].x=6030+150*(cb-1);
				players[i].y=6140;
			}
		}
	}
	win[0]='\0';
	gametime=5*60;
}
void update(void){
	int dx=0,dy=0;
	if(IsKeyDown(KEY_W)){
		players[nme].tdy=-1;
		dy=-1;
	}
	else if (IsKeyDown(KEY_S)) {
		players[nme].tdy=1;
		dy=1;
	}
	if(IsKeyDown(KEY_A)){
		players[nme].tdx=-1;
		dx=-1;
	}
	else if(IsKeyDown(KEY_D)){
		players[nme].tdx=+1;
		dx=1;
	}
	players[nme].x+=speed*dx;
	for(int i = 0; i<144; i++){
		if(players[nme].x+plw>houses[i].x+20 && players[nme].x<houses[i].x+housew-20 && players[nme].y+plh>houses[i].y+250 && players[nme].y+plh-10<houses[i].y+househ){
			players[nme].x-=speed*dx;
		}
	}
	players[nme].y+=speed*dy;
	for(int i = 0; i<144; i++){
		if(players[nme].x+plw>houses[i].x+20 && players[nme].x<houses[i].x+housew-20 && players[nme].y+plh>houses[i].y+250 && players[nme].y+plh-10<houses[i].y+househ){
			players[nme].y-=speed*dy;
		}
	}
	cam.x+=(players[nme].x-winw/2-cam.x)*0.1;
	cam.y+=(players[nme].y-winh/2-cam.y)*0.1;
	for(int i=0;i<144;i++){
		if(IsKeyPressed(KEY_SPACE) && !houses[i].looted && players[nme].x+plw<=houses[i].x+housew-160 && players[nme].x>=houses[i].x+160 && players[nme].y+plh>houses[i].y+househ-20 && players[nme].y+plh-10<houses[i].y+househ+20){
			gamestate=minigamestate;
			mini=(minigame){0};
			mini.type=houses[i].minigame;
			mini.house=i;
			initminigame();
		}
	}
	if(gametime<=0){
		gameoverevaluate();
		gamestate=endmenu;
	}
}

void updateanddrawui(){
	if(gamestate==mainmenu){
		//textbox
		if(GetMouseX()>900*d.x && GetMouseY()>750*d.y && GetMouseX()<1608*d.x && GetMouseY()<882*d.y){
			int c,count=strlen(names[0]);
			while((c=GetCharPressed())){
				if(count<16){
					names[0][count]=c;
					names[0][count+1]='\0';
					count++;
				}
			}
			int len = strlen(names[0]);
			if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && len > 0) {
				names[0][len-1]='\0';
			}
		}
		//host and join
		if(GetMouseX()>1100*d.x && GetMouseY()>140*d.y && GetMouseX()<1676*d.x && GetMouseY()<272*d.y && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && names[0][0]!='\0') {nme=0; PlaySound(click); initlobby();}
		if(GetMouseX()>1292*d.x && GetMouseY()>344*d.y && GetMouseX()<1676*d.x && GetMouseY()<476*d.y && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && names[0][0]!='\0') {nme=1; PlaySound(click); gamestate=join;}
	}else if(gamestate==join){
		if(GetMouseX()>900*d.x && GetMouseY()>500*d.y && GetMouseX()<1608*d.x && GetMouseY()<632*d.y){
			int c,count=strlen(ipstr);
			while((c=GetCharPressed())){
				if(count<20){
					ipstr[count]=c;
					ipstr[count+1]='\0';
					count++;
				}
			}
			int len = strlen(ipstr);
			if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && len > 0) {
				ipstr[len-1]='\0';
			}
		}
		if(GetMouseX()>1045*d.x && GetMouseY()>700*d.y && GetMouseX()<1621*d.x && GetMouseY()<832*d.y && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && strlen(ipstr)>=8) {PlaySound(click); initlobby();};
	}else if(gamestate==lobby){
		if(GetMouseX()>1020*d.x && GetMouseY()>650*d.y && GetMouseX()<1512*d.x && GetMouseY()<782*d.y && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
			PlaySound(click);
			xy pack = {7,nme};
			ready[nme]=1;
			if(nme!=0){
				ENetPacket *p = enet_packet_create(&pack, sizeof(pack), ENET_PACKET_FLAG_RELIABLE);
				if (enet_peer_send(peer, 0, p) != 0) enet_packet_destroy(p);
			} else {
				enet_host_broadcast(net, 0, enet_packet_create(&pack, sizeof(pack),ENET_PACKET_FLAG_RELIABLE));
			}
		}
		//start
		if(!nme && (active[0] + active[1] + active[2] + active[3]) > 1 && GetMouseX()>1020*d.x && GetMouseY()>820*d.y && GetMouseX()<1524*d.x && GetMouseY()<952*d.y && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
			PlaySound(click);
			int allready = 1;
			for(int i = 0;i<4;i++){
				if(active[i]==1 && ready[i]!=1){
					allready=0;
					break;
				}
			}
			if(allready){
				seed=GetRandomValue(1, 160);
				char teams[]={'r','r','b','b'};
				for(int i = 3;i>0;i--){
					int j = GetRandomValue(0, i);
					char temp = teams[i];
					teams[i]=teams[j];
					teams[j]=temp;
				}
				int cr=0,cb=0;
				for(int i = 0; i<4;i++){
					if(active[i]==1){
						if(teams[i]=='r') cr++;
						else if(teams[i]=='b') cb++;
					}
				}
				if(cr==0 || cb==0){
					int i;
					while(active[i=GetRandomValue(0, 3)]==0);
					if(cr==0) teams[i]='r';
					else if(cb==0) teams[i]='b';
				}
				for(int i = 0;i<4;i++){
					players[i].team=teams[i];
				}
				startpacket pack = {6,{},seed};
				strncpy(pack.idt, teams, sizeof(teams));
				enet_host_broadcast(net, 0, enet_packet_create(&pack, sizeof(pack),ENET_PACKET_FLAG_RELIABLE));
				init();
			}
		}
	}else if(gamestate==endmenu && !nme){
		if(GetMouseX()>0*d.x && GetMouseY()>923*d.y && GetMouseX()<1692*d.x && GetMouseY()<1055*d.y && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
			uint8_t type = 8;
			enet_host_broadcast(net, 0, enet_packet_create(&type, sizeof(type), ENET_PACKET_FLAG_RELIABLE));
			backtolobby();
		}
	}
}
int randseeded(int min, int max){
	rng^=rng<<13;
	rng^=rng>>17;
	rng^=rng<<5;
	return min+rng%(max-min+1);
}

house randcore(Area a){
	house core;
	do{
		core.x=a.x+randseeded(1000,3000-housew);
		core.y=a.y+randseeded(1000,3000-househ);
	}while(overlapspawn(core));
	core.looted=0;
	return core;
}
house randhouse(house core){
	float angle = randseeded(0,359)*3.14159265f/180.0f;
	float dist = randseeded(500,2500);
	house h = {core.x+cosf(angle)*dist, core.y+sinf(angle)*dist,0};
	return h;
}

void generatehouses(unsigned int seed){
	rng = seed?seed:1;
	int n;
	for(int a = 0;a<9;a++){
		Area area = {a%3*4000,a/3*4000,a%3*4000+4000,a/3*4000+4000};
		house *ab = &houses[a*16];
		ab[0]=randcore(area);
		n=1;
		while(n<16){
			ab[n]=randhouse(ab[0]);
			if(!inarea(area, ab[n]) || overlapspawn(ab[n])) continue;
			int ok = 1;
			for(int i=0;i<n;i++){
				Area box = {ab[n].x-75,ab[n].y-75,ab[n].x+housew+75,ab[n].y+househ+75};
				if(overlaps(box, ab[i])){
					ok=0; break;
				}
			}
			if(ok) n++;
		}
	}
	sort(houses, 144);
	for(int i = 0;i<144;i++) {
		minigametype type = randseeded(0, 2);
		houses[i].minigame=type;
	}
}
