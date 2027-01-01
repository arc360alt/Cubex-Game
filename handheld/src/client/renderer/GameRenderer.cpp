#include "GameRenderer.h"
#include "gles.h"

#include "../../util/PerfTimer.h"

#include "LevelRenderer.h"
#include "Chunk.h"
#include "ItemInHandRenderer.h"
#include "culling/AllowAllCuller.h"
#include "culling/FrustumCuller.h"
#include "entity/EntityRenderDispatcher.h"
#include "../Minecraft.h"
#include "../gamemode/GameMode.h"
#include "../particle/ParticleEngine.h"
#include "../player/LocalPlayer.h"
#include "../gui/Screen.h"
#include "../../world/level/Level.h"
#include <cmath>
#include "../../world/entity/Mob.h"
#include "../../world/level/chunk/ChunkCache.h"
#include "../../world/level/material/Material.h"
#include "../../world/Facing.h"
#include "../../platform/input/Controller.h"
#include "../../platform/input/Keyboard.h"
#include "../../platform/input/Mouse.h"
#include "../../platform/input/Multitouch.h"
#include "../../NinecraftApp.h"
#include "../../world/level/tile/Tile.h"
#include "../player/input/IInputHolder.h"
#include "Textures.h"
#include "../gui/components/ImageButton.h"
#include "Tesselator.h"

static int _shTicks = -1;

GameRenderer::GameRenderer( Minecraft* mc )
:	mc(mc),
	renderDistance(0),
	_tick(0),
	_lastTickT(0),
	fovOffset(0),
	fovOffsetO(0),
	fov(1), oFov(1),
	_setupCameraFov(0),
	zoomBase(40.0f),
	zoom(1), zoom_x(0), zoom_y(0),
	cameraRoll(0), cameraRollO(0),
	pickDirection(1, 0, 0),

	thirdDistance(4), thirdDistanceO(4),
	thirdRotation(0), thirdRotationO(0),
	thirdTilt(0), thirdTiltO(0),

	fogBr(0), fogBrO(0),
	caveDarkO(0), caveDark(0),

	fr(0), fg(0), fb(0),
	_rotX(0), _rotY(0),
	_rotXlast(0), _rotYlast(0),
	useScreenScissor(false)
{
	saveMatrices();

	itemInHandRenderer = new ItemInHandRenderer(mc);

	EntityRenderDispatcher* e = EntityRenderDispatcher::getInstance();
	e->itemInHandRenderer = itemInHandRenderer;
	e->textures = mc->textures;
}

GameRenderer::~GameRenderer() {
	delete itemInHandRenderer;
}

void renderCursor(float x, float y, Minecraft* minecraft) {
	Tesselator& t = Tesselator::instance;

	minecraft->textures->loadAndBindTexture("gui/cursor.png");
	glEnable(GL_BLEND);

	const float s = 32;
	const float width = 16;
	const float height = 16;
	t.begin();
	t.color(0xffffffff);
	t.vertexUV(x, y + (float)height, 0, 0, 1);
	t.vertexUV(x + (float)width, y + (float)height, 0, 1, 1);
	t.vertexUV(x + (float)width, y, 0, 1, 0);
	t.vertexUV(x, y, 0, 0, 0);
	t.draw();

	glDisable(GL_BLEND);
}

/*private*/
void GameRenderer::setupCamera(float a, int eye) {
    // Must match LevelRenderer::allChanged() DIST_TABLE exactly.
    static const int DIST_TABLE[8] = {512, 256, 128, 64, 768, 1024, 1536, 2048};
    int vd = mc->options.viewDistance & 7;
    renderDistance = (float)DIST_TABLE[vd];
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
    if (renderDistance > 1024.0f) renderDistance = 1024.0f;
#else
    if (renderDistance > 400.0f)  renderDistance = 400.0f;
#endif
#if defined(ANDROID)
    if (mc->isPowerVR() && vd <= 2)
		renderDistance *= 0.8f;
#endif

	glMatrixMode(GL_PROJECTION);
    glLoadIdentity2();

    float stereoScale = 0.07f;
    if (mc->options.anaglyph3d) glTranslatef2(-(eye * 2 - 1) * stereoScale, 0, 0);
    if (zoom != 1) {
        glTranslatef2((float) zoom_x, (float) -zoom_y, 0);
		glScalef2(zoom, zoom, 1);
        gluPerspective(_setupCameraFov = getFov(a, true), mc->width / (float) mc->height, 0.05f, renderDistance);
    } else {
        gluPerspective(_setupCameraFov = getFov(a, true), mc->width / (float) mc->height, 0.05f, renderDistance);
    }

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity2();
    if (mc->options.anaglyph3d) glTranslatef2((eye * 2 - 1) * 0.10f, 0, 0);

    bobHurt(a);
    if (mc->options.bobView) bobView(a);
	 
	moveCameraToPlayer(a);
}

extern int _t_keepPic;

/*public*/
void GameRenderer::render(float a) {
	// (see Level::fullbright)
	struct FrameFlag {
		FrameFlag() { Level::renderingFrame = true; }
		~FrameFlag() { Level::renderingFrame = false; }
	} frameFlag;
	TIMER_PUSH("mouse");
	if (mc->player && mc->mouseGrabbed) {
        mc->mouseHandler.poll();
        //printf("Controller.x,y : %f,%f\n", Controller::getX(0), Controller::getY(0));

        float ss = mc->options.sensitivity * 0.6f + 0.2f;
        float sens = (ss * ss * ss) * 8;
        float xo = mc->mouseHandler.xd * sens * 4.f;
        float yo = mc->mouseHandler.yd * sens * 4.f;

		const float now = _tick + a;
		float deltaT = now - _lastTickT;
		if (deltaT > 3.0f) deltaT = 3.0f;
		_lastTickT = now;

		_rotX += xo;
		_rotY += yo;

        int yAxis = -1;
        if (mc->options.invertYMouse) yAxis = 1;

		bool screenCovering = mc->screen && !mc->screen->passEvents;
		if (!screenCovering)
		{
			mc->player->turn(deltaT * _rotXlast, deltaT * _rotYlast * yAxis);
		}
    }

	int xMouse = (int)(Mouse::getX() * Gui::InvGuiScale);
	int yMouse = (int)(Mouse::getY() * Gui::InvGuiScale);
	if (mc->useTouchscreen()) {
		const int pid = Multitouch::getFirstActivePointerIdExThisUpdate();
		if (pid >= 0) {
			xMouse = (int)(Multitouch::getX(pid) * Gui::InvGuiScale);
			yMouse = (int)(Multitouch::getY(pid) * Gui::InvGuiScale);
		} else {
			xMouse = -9999;
			yMouse = -9999;
		}
	}
	TIMER_POP();

	bool hasClearedColorBuffer = false;
	bool hasSetupGuiScreen = false;
	useScreenScissor = false;
	if (mc->isLevelGenerated()) {

		TIMER_PUSH("level");
		if (_t_keepPic < 0) {
		if (!(mc->screen && !mc->screen->renderGameBehind())) {

			if (mc->screen && mc->screen->hasClippingArea(screenScissorArea))
				useScreenScissor = true;

			renderLevel(a);
			hasClearedColorBuffer = true;

			if (!mc->options.hideGui) {
				TIMER_POP_PUSH("gui");
				setupGuiScreen(false);
				hasSetupGuiScreen = true;
				mc->gui.render(a, mc->screen != NULL, xMouse, yMouse);
			}
		}}
		TIMER_POP();

	} else {
        glViewport(0, 0, mc->width, mc->height);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity2();
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity2();
        setupGuiScreen(true);
		hasSetupGuiScreen = true;
		hasClearedColorBuffer = true;
    }
	//@todo
	if (!hasSetupGuiScreen)
		setupGuiScreen(!hasClearedColorBuffer);

	if (mc->player && mc->screen == NULL) {
		if (mc->inputHolder) mc->inputHolder->render(a);
		if (mc->player->input) mc->player->input->render(a);
	}

    if (mc->screen != NULL) {
		if (useScreenScissor)
			glDisable2(GL_SCISSOR_TEST);

		mc->screen->render(xMouse, yMouse, a);
#ifdef RPI
		renderCursor(xMouse, yMouse, mc);
#endif
		// Screen might have been removed, so check it again
		if (mc->screen && !mc->screen->isInGameScreen())
			sleepMs(15);
    }

}

/*public*/
void GameRenderer::renderLevel(float a) {

    if (mc->cameraTargetPlayer == NULL) {
		if (mc->player)
		{
			mc->cameraTargetPlayer = mc->player;
		}
		else
		{
			return;
		}
    }

	TIMER_PUSH("pick");
    pick(a);

    Mob* cameraEntity = mc->cameraTargetPlayer;
    LevelRenderer* levelRenderer = mc->levelRenderer;
    ParticleEngine* particleEngine = mc->particleEngine;
    // Origin-subtracted for the same reason as LevelRenderer's camera
    // offset (see the comment on Chunk::originX) - frustum culling below
    // compares this against chunk AABBs that are also baked relative to
    // that origin, so both sides need to agree or culling flips unstably.
    float xOff = cameraEntity->xOld + (cameraEntity->x - cameraEntity->xOld) * a - Chunk::originX;
    float yOff = cameraEntity->yOld + (cameraEntity->y - cameraEntity->yOld) * a;
    float zOff = cameraEntity->zOld + (cameraEntity->z - cameraEntity->zOld) * a - Chunk::originZ;

    for (int i = 0; i < 2; i++) {
        if (mc->options.anaglyph3d) {
            if (i == 0) glColorMask(false, true, true, false);
            else glColorMask(true, false, false, false);
        }

		TIMER_POP_PUSH("clear");
		glViewport(0, 0, mc->width, mc->height);
		setupClearColor(a);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glEnable2(GL_CULL_FACE);

		TIMER_POP_PUSH("camera");
        setupCamera(a, i);
		saveMatrices();

		if (useScreenScissor) {
			glEnable2(GL_SCISSOR_TEST);
			glScissor(	screenScissorArea.x, screenScissorArea.y,
						screenScissorArea.w, screenScissorArea.h);
		}
		
//         if(mc->options.fancyGraphics) {
// 			setupFog(-1);
// 			TIMER_POP_PUSH("sky");
// 			glFogf(GL_FOG_START, renderDistance  * 0.2f);
// 			glFogf(GL_FOG_END, renderDistance *0.75);
//             levelRenderer->renderSky(a);
// 			glFogf(GL_FOG_START, renderDistance  * 0.6f);
// 			glFogf(GL_FOG_END, renderDistance);
//         }
        glEnable2(GL_FOG);
        setupFog(1);

        if (mc->options.ambientOcclusion) {
            glShadeModel2(GL_SMOOTH);
		}
        
		TIMER_POP_PUSH("frustrum");
		FrustumCuller frustum;
        frustum.prepare(xOff, yOff, zOff);

		TIMER_POP_PUSH("culling");
        mc->levelRenderer->cull(&frustum, a);
        mc->levelRenderer->updateDirtyChunks(cameraEntity, false);

		if(mc->options.fancyGraphics) {
			prepareAndRenderClouds(levelRenderer, a);
		}

        setupFog(0);
        glEnable2(GL_FOG);

		glEnable2(GL_TEXTURE_2D);
		mc->textures->loadAndBindTexture("terrain.png");
        glDisable2(GL_ALPHA_TEST);
        glDisable2(GL_BLEND);
        glEnable2(GL_CULL_FACE);

		TIMER_POP_PUSH("terrain-0");
        levelRenderer->render(cameraEntity, 0, a);

		TIMER_POP_PUSH("terrain-1");
        glEnable2(GL_ALPHA_TEST);
        levelRenderer->render(cameraEntity, 1, a);
        
        glShadeModel2(GL_FLAT);
		TIMER_POP_PUSH("entities");
		mc->levelRenderer->renderEntities(cameraEntity->getPos(a), &frustum, a);
//        setupFog(0);
		TIMER_POP_PUSH("particles");
        particleEngine->render(cameraEntity, a);

		glDisable2(GL_BLEND);
        glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        setupFog(0);
        glEnable2(GL_BLEND);
        glDisable2(GL_CULL_FACE);
		glDepthMask(GL_FALSE);
        glDisable2(GL_ALPHA_TEST);
		mc->textures->loadAndBindTexture("terrain.png");
        //if (mc->options.fancyGraphics) {
        //    glColorMask(false, false, false, false);
        //    int visibleWaterChunks = levelRenderer->render(cameraEntity, 1, a);
        //    glColorMask(true, true, true, true);
        //    if (mc->options.anaglyph3d) {
        //        if (i == 0) glColorMask(false, true, true, false);
        //        else glColorMask(true, false, false, false);
        //    }
        //    if (visibleWaterChunks > 0) {
        //        levelRenderer->renderSameAsLast(1, a);
        //    }
        //} else
		{
			//glDepthRangef(0.1f, 1.0f);
			//glDepthMask(GL_FALSE);
			TIMER_POP_PUSH("terrain-water");
			glEnable2(GL_DEPTH_TEST);
            levelRenderer->render(cameraEntity, 2, a);
			//glDepthRangef(0, 1);

        }
        
		glDepthMask(GL_TRUE);
        glEnable2(GL_CULL_FACE);
        glDisable2(GL_BLEND);
        glEnable2(GL_ALPHA_TEST);

		if (/*!Minecraft::FLYBY_MODE &&*/ zoom == 1 && cameraEntity->isPlayer()) {
			if (mc->hitResult.isHit() && !cameraEntity->isUnderLiquid(Material::water)) {
				TIMER_POP_PUSH("select");
				Player* player = (Player*) cameraEntity;
				if (mc->useTouchscreen()) {
					levelRenderer->renderHitSelect(player, mc->hitResult, 0, NULL, a);
				} else {
					levelRenderer->renderPlacementOutline(player, mc->hitResult, a);
				}
				levelRenderer->renderHit(player, mc->hitResult, 0, NULL, a);
			}
		}

		TIMER_POP_PUSH("weather");
		renderWeather(a);

		glDisable2(GL_FOG);
//
//        setupFog(0);
//        glEnable2(GL_FOG);
////        levelRenderer->renderClouds(a);
//        glDisable2(GL_FOG);
        setupFog(1);

        if (zoom == 1) {
			TIMER_POP_PUSH("hand");
            glClear(GL_DEPTH_BUFFER_BIT);
            renderItemInHand(a, i);
        }

        if (!mc->options.anaglyph3d) {
			TIMER_POP();
            return;
        }
    }
    glColorMask(true, true, true, false);
	TIMER_POP();
}

void GameRenderer::tickFov() {
	if (mc->cameraTargetPlayer != mc->player)
		return;

	oFov = fov;
	fov += (mc->player->getFieldOfViewModifier() - fov) * 0.5f;

	// X key scope zoom: smoothly lerp FOV offset toward zoomBase (adjustable by scroll)
	float zoomTarget = (!mc->screen && mc->options.keyZoom.key && Keyboard::isKeyDown(mc->options.keyZoom.key)) ? -zoomBase : 0.0f;
	fovOffset += (zoomTarget - fovOffset) * 0.35f;
}

void GameRenderer::adjustZoom(int scrollDir) {
	// Each scroll step changes zoom magnitude by 5 degrees. The upper bound
	// used to be a flat 65, which (with the default 70-degree FOV option)
	// only ever let the resulting FOV shrink to 5 degrees - not much zoom.
	// Instead cap it so the resulting FOV (fieldOfView - zoomBase) can go
	// down to MIN_ZOOMED_FOV, whatever the user's FOV option is set to -
	// this both allows much tighter zoom at default settings and stays
	// safe (never hits a zero/negative FOV, which gluPerspective can't
	// handle) if the user has FOV set low (options allow down to 30).
	const float MIN_ZOOMED_FOV = 1.0f;
	zoomBase -= scrollDir * 5.0f;
	float maxZoomBase = mc->options.fieldOfView - MIN_ZOOMED_FOV;
	if (zoomBase < 10.0f) zoomBase = 10.0f;
	if (zoomBase > maxZoomBase) zoomBase = maxZoomBase;
}

/*private*/
float GameRenderer::getFov(float a, bool applyEffects) {
    Mob* player = mc->cameraTargetPlayer;
    float fov = mc->options.fieldOfView;

	if (applyEffects)
		fov *= this->oFov + (this->fov - this->oFov) * a;

    if (player->isUnderLiquid(Material::water)) fov = 60;
    if (player->health <= 0) {
        float duration = player->deathTime + a;

        fov /= ((1 - 500 / (duration + 500)) * 2.0f + 1);
    }
    return fov + fovOffsetO + (fovOffset - fovOffsetO) * a;
}

/*private*/
void GameRenderer::moveCameraToPlayer(float a) {
    Entity* player = mc->cameraTargetPlayer;

    float heightOffset = player->heightOffset - 1.62f;

    float x = player->xo + (player->x - player->xo) * a;
    float y = player->yo + (player->y - player->yo) * a - heightOffset;
	//printf("camera y: %f\n", y);
    float z = player->zo + (player->z - player->zo) * a;

	//printf("rot: %f %f\n", cameraRollO, cameraRoll);
    glRotatef2(cameraRollO + (cameraRoll - cameraRollO) * a, 0, 0, 1);

	//LOGI("player. alive, removed: %d, %d\n", player->isAlive(), player->removed);
	if(player->isPlayer() && ((Player*)player)->isSleeping()) {
		heightOffset += 1.0;
		glTranslatef(0.0f, 0.3f, 0);
		if (!mc->options.fixedCamera) {
			int t = mc->level->getTile(Mth::floor(player->x), Mth::floor(player->y), Mth::floor(player->z));
			if (t == Tile::bed->id) {
				int data = mc->level->getData(Mth::floor(player->x), Mth::floor(player->y), Mth::floor(player->z));

				int direction = data & 3;
				glRotatef(float(direction * 90), 0, 1, 0);
			}
			glRotatef(player->yRotO + (player->yRot - player->yRotO) * a + 180, 0, -1, 0);
			glRotatef(player->xRotO + (player->xRot - player->xRotO) * a, -1, 0, 0);
		}
	} else if (mc->options.thirdPersonView != 0) {
        float cameraDist = thirdDistanceO + (thirdDistance - thirdDistanceO) * a;
        bool frontView = (mc->options.thirdPersonView == 2);

        if (mc->options.fixedCamera) {

            float rotationY = thirdRotationO + (thirdRotation - thirdRotationO) * a;
            float xRot = thirdTiltO + (thirdTilt - thirdTiltO) * a;

            glTranslatef2(0, 0, (float) -cameraDist);
            glRotatef2(xRot, 1, 0, 0);
            glRotatef2(rotationY, 0, 1, 0);
        } else {
            // For front view: yRot+180 places camera in front horizontally; -xRot mirrors the
            // pitch so looking up puts the camera above (not below through the floor).
            float yRot = frontView ? player->yRot + 180.0f : player->yRot;
            float xRot = frontView ? -player->xRot : player->xRot;
            float xd = -Mth::sin(yRot / 180 * Mth::PI) * Mth::cos(xRot / 180 * Mth::PI) * cameraDist;
            float zd = Mth::cos(yRot / 180 * Mth::PI) * Mth::cos(xRot / 180 * Mth::PI) * cameraDist;
            float yd = -Mth::sin(xRot / 180 * Mth::PI) * cameraDist;

            for (int i = 0; i < 8; i++) {
                float xo = (float)((i & 1) * 2 - 1);
                float yo = (float)(((i >> 1) & 1) * 2 - 1);
                float zo = (float)(((i >> 2) & 1) * 2 - 1);

                xo *= 0.1f;
                yo *= 0.1f;
                zo *= 0.1f;

                HitResult hr = mc->level->clip(Vec3(x + xo, y + yo, z + zo), Vec3(x - xd + xo + zo, y - yd + yo, z - zd + zo));
				if (hr.type != NO_HIT) {
                    float dist = hr.pos.distanceTo(Vec3(x, y, z));
                    if (dist < cameraDist) cameraDist = dist;
                }
            }

            glTranslatef2(0, 0, (float) -cameraDist);
            if (frontView) {
                glRotatef2(180.0f, 0, 1, 0);
            }
        }
    } else {
        glTranslatef2(0, 0, -0.1f);
    }

    if (!mc->options.fixedCamera) {
        glRotatef2(player->xRotO + (player->xRot - player->xRotO) * a, 1.0f, 0.0f, 0.0f);
        glRotatef2(player->yRotO + (player->yRot - player->yRotO) * a + 180, 0, 1, 0);
		//if (_t_keepPic > 0)
	}
    glTranslatef2(0, heightOffset, 0);
}

/*private*/
void GameRenderer::bobHurt(float a) {
    Mob* player = mc->cameraTargetPlayer;

    float hurt = player->hurtTime - a;

    if (player->health <= 0) {
        float duration = player->deathTime + a;
        glRotatef2(40 - (40 * 200) / (duration + 200), 0, 0, 1);
    }

    if (player->hurtTime <= 0) return;

	hurt /= player->hurtDuration;
    hurt = (float) Mth::sin(hurt * hurt * hurt * hurt * Mth::PI);

    float rr = player->hurtDir;

    glRotatef2(-rr, 0, 1, 0);
    glRotatef2(-hurt * 14, 0, 0, 1);
    glRotatef2(+rr, 0, 1, 0);
}

/*private*/
void GameRenderer::bobView(float a) {
    //if (mc->options.thirdPersonView) return;
	if (!(mc->cameraTargetPlayer->isPlayer())) {
        return;
    }
    Player* player = (Player*) mc->cameraTargetPlayer;

    float wda = player->walkDist - player->walkDistO;
    float b = -(player->walkDist + wda * a);
    float bob = player->oBob + (player->bob - player->oBob) * a;
    float tilt = player->oTilt + (player->tilt - player->oTilt) * a;
    glTranslatef2((float) Mth::sin(b * Mth::PI) * bob * 0.5f, -(float) std::abs(Mth::cos(b * Mth::PI) * bob), 0);
    glRotatef2((float) Mth::sin(b * Mth::PI) * bob * 3, 0, 0, 1);
    glRotatef2((float) std::abs(Mth::cos(b * Mth::PI - 0.2f) * bob) * 5, 1, 0, 0);
    glRotatef2((float) tilt, 1, 0, 0);
}

/*private*/
void GameRenderer::setupFog(int i) {
    Mob* player = mc->cameraTargetPlayer;
	float fogBuffer[4] = {fr, fg, fb, 1};

    glFogfv(GL_FOG_COLOR, (GLfloat*)fogBuffer);
    glColor4f2(1, 1, 1, 1);

    if (player->isUnderLiquid(Material::water)) {
        glFogx(GL_FOG_MODE, GL_EXP);
        glFogf(GL_FOG_DENSITY, 0.1f); // was 0.06

//        float rr = 0.4f;
//        float gg = 0.4f;
//        float bb = 0.9f;
//
//        if (mc->options.anaglyph3d) {
//            float rrr = (rr * 30 + gg * 59 + bb * 11) / 100;
//            float ggg = (rr * 30 + gg * 70) / (100);
//            float bbb = (rr * 30 + bb * 70) / (100);
//
//            rr = rrr;
//            gg = ggg;
//            bb = bbb;
//        }
    } else if (player->isUnderLiquid(Material::lava)) {
        glFogx(GL_FOG_MODE, GL_EXP);
        glFogf(GL_FOG_DENSITY, 2.f); // was 0.06
//        float rr = 0.4f;
//        float gg = 0.3f;
//        float bb = 0.3f;
//
//        if (mc->options.anaglyph3d) {
//            float rrr = (rr * 30 + gg * 59 + bb * 11) / 100;
//            float ggg = (rr * 30 + gg * 70) / (100);
//            float bbb = (rr * 30 + bb * 70) / (100);
//
//            rr = rrr;
//            gg = ggg;
//            bb = bbb;
//        }
    } else {
        glFogx(GL_FOG_MODE, GL_LINEAR);
        glFogf(GL_FOG_START, renderDistance * 0.6f);
        glFogf(GL_FOG_END, renderDistance);
        if (i < 0) {
            glFogf(GL_FOG_START, 0);
            glFogf(GL_FOG_END, renderDistance * 1.0f);
        }

        if (mc->level->dimension->foggy) {
            glFogf(GL_FOG_START, 0);
        }
    }

    glEnable2(GL_COLOR_MATERIAL);
    //glColorMaterial(GL_FRONT, GL_AMBIENT);
}

void GameRenderer::updateAllChunks() {
    mc->levelRenderer->updateDirtyChunks(mc->cameraTargetPlayer, true);
}

bool GameRenderer::updateFreeformPickDirection(float a, Vec3& outDir) {

    if (!mc->inputHolder->allowPicking()) {
        _shTicks = 1;
        return false;
    }

    Vec3 c = mc->cameraTargetPlayer->getPos(a);

    bool firstPerson = (mc->options.thirdPersonView == 0);
    const float PickingDistance = firstPerson? 6.0f : 12.0f;

    _shTicks = -1;

    int vp[4] = {0, 0, mc->width, mc->height};
    float pt[3];
    float x = mc->inputHolder->mousex;
    float y = mc->height - mc->inputHolder->mousey;

    //sw.start();

    if (!glhUnProjectf(x, y, 1, lastModelMatrix, lastProjMatrix, vp, pt)) {
        return false;
    }
    Vec3 p1(pt[0] + c.x, pt[1] + c.y, pt[2] + c.z);

    glhUnProjectf(x, y, 0, lastModelMatrix, lastProjMatrix, vp, pt);
    Vec3 p0(pt[0] + c.x, pt[1] + c.y, pt[2] + c.z);

    outDir = (p1 - p0).normalized();
    p1 = p0 + outDir * PickingDistance;

    //sw.stop();
    //sw.printEvery(30, "unproject ");

    const HitResult& hit = mc->hitResult = mc->level->clip(p0, p1, false);

    // If in 3rd person view - verify that the hit target is within range
    if (!firstPerson && hit.isHit()) {
        const float MaxSqrDist = PickingDistance*PickingDistance;
        if (mc->cameraTargetPlayer->distanceToSqr((float)hit.x, (float)hit.y, (float)hit.z) > MaxSqrDist)
            mc->hitResult.type = NO_HIT;
    }
    return true;
}

/*public*/
void GameRenderer::pick(float a) {
	if (mc->level == NULL) return;
    if (mc->cameraTargetPlayer == NULL) return;
	if (!mc->cameraTargetPlayer->isAlive()) return;

    float range = mc->gameMode->getPickRange();
    bool isPicking = true;

    bool freeform = mc->useTouchscreen()  && !mc->options.isJoyTouchArea;
    if (freeform) {
        isPicking = updateFreeformPickDirection(a, pickDirection);
    } else {
        mc->hitResult = mc->cameraTargetPlayer->pick(range, a);
        pickDirection = mc->cameraTargetPlayer->getViewVector(a);
    }

    Vec3  from = mc->cameraTargetPlayer->getPos(a);
    float dist = range;
	if (mc->hitResult.isHit()) {
        dist = mc->hitResult.pos.distanceTo(from);
    }

	if (mc->gameMode->isCreativeType()) {
        /*dist =*/ range = 12;
    } else {
        if (dist > 3) dist = 3;
        range = dist;
    }

    Vec3 pv = (pickDirection * range);
    Vec3 to  = from + pv;
    mc->cameraTargetPlayer->aimDirection = pickDirection;

    Entity* hovered = NULL;
    const float g = 1;
    AABB aabb = mc->cameraTargetPlayer->bb.expand(pv.x, pv.y, pv.z).grow(g, g, g);
	EntityList& objects = mc->level->getEntities(mc->cameraTargetPlayer, aabb);
    float nearest = 0;
    for (unsigned int i = 0; i < objects.size(); i++) {
        Entity* e = objects[i];
        if (!e->isPickable()) continue;

        float rr = e->getPickRadius();
        AABB bb = e->bb.grow(rr, rr, rr);
        HitResult p = bb.clip(from, to);
		//printf("Clip Hitresult %d (%d)\n", p.type, p.isHit());

        if (bb.contains(from)) {
            //@todo: hovered = e; break; ?
            if (nearest >= 0) {
                hovered = e;
                nearest = 0;
            }
		} else if (p.isHit()) {
            float dd = from.distanceTo(p.pos);
            if (dd < nearest || nearest == 0) {
                hovered = e;
                nearest = dd;
            }
        }
    }

    if (hovered != NULL) {
		if(nearest < dist) {
			mc->hitResult = HitResult(hovered);
		}
    }
	else if (isPicking && !mc->hitResult.isHit()) {
		// if we don't have a hit result, attempt to hit the edge of the block we are standing on
		// (this is an pocket edition simplification to help building floors)
        //LOGI("hovered : %d (%f)\n", mc->hitResult.type, viewVec.y);
		if (pickDirection.y < -.7f) {
			// looking down by more than roughly 45 degrees, fetch a hit to the block standing on
			Vec3 to = from.add(0, -2.0f, 0);

			HitResult downHitResult = mc->level->clip(from, to);
			if (downHitResult.isHit()) {
				mc->hitResult = downHitResult;
				mc->hitResult.indirectHit = true;
				// change face (not up)
				if (std::abs(pickDirection.x) > std::abs(pickDirection.z)) {
                    mc->hitResult.f = (pickDirection.x < 0)? 4 : 5;
				} else {
                    mc->hitResult.f = (pickDirection.z < 0)? 2 : 3;
				}
			}
		}
	}
}
/*public*/
void GameRenderer::tick(int nTick, int maxTick) {
	--_t_keepPic;

	if (!mc->player)
	{
		return;
	}

	if (--_shTicks == 0)
		mc->hitResult.type = NO_HIT;

	//_rotXlast = _rotX;
	//_rotYlast = _rotY;

	//LOGI("x: %f\n", _rotX);

    if (nTick == maxTick) {
        const float tickMult = 1.0f / (float)(1 + maxTick);
        _rotXlast = 0.4f * std::pow(std::abs(_rotX), 1.2f) * tickMult;
        if (_rotX < 0) _rotXlast = -_rotXlast;

        _rotYlast = 0.4f * std::pow(std::abs(_rotY), 1.2f) * tickMult;
        if (_rotY < 0) _rotYlast = -_rotYlast;

        _rotX = 0;
        _rotY = 0;
    }

    fogBrO = fogBr;
    thirdDistanceO = thirdDistance;
    thirdRotationO = thirdRotation;
    thirdTiltO = thirdTilt;
    fovOffsetO = fovOffset;
    cameraRollO = cameraRoll;

    if (mc->cameraTargetPlayer == NULL) {
        mc->cameraTargetPlayer = mc->player;
    }

	tickFov();

    float brr = mc->level->getBrightness(	Mth::floor(mc->cameraTargetPlayer->x),
											Mth::floor(mc->cameraTargetPlayer->y),
											Mth::floor(mc->cameraTargetPlayer->z));
    if (Level::fullbright) brr = 1;
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
    // Sky light only, and the brightest of the blocks around the head: the
    // single block at eye level is solid when jumping into a low ceiling
    // (reads as 0 and greyed the sky), and a held torch shouldn't light the
    // sky up either.
    int headSky = 15;
    {
        Level* level = mc->level;
        Mob* p = mc->cameraTargetPlayer;
        const int px = Mth::floor(p->x), pz = Mth::floor(p->z);
        const int ey = Mth::floor(p->y), fy = Mth::floor(p->y - p->heightOffset + 0.1f);
        headSky = 0;
        static const int off[5][2] = { {0,0}, {1,0}, {-1,0}, {0,1}, {0,-1} };
        for (int i = 0; i < 5; i++) {
            int s = level->getBrightness(LightLayer::Sky, px + off[i][0], ey, pz + off[i][1]);
            if (s > headSky) headSky = s;
        }
        int s = level->getBrightness(LightLayer::Sky, px, fy, pz);
        if (s > headSky) headSky = s;
        if (headSky > 15) headSky = 15;
        if (!level->dimension->hasCeiling && !Level::fullbright) {
            const float c = level->dimension->skyCurve[headSky];
            brr = c + (1 - c) * 0.15f;   // never quite black from this alone
        }
    }
#endif

	int _vdClamped = mc->options.viewDistance & 7; if (_vdClamped > 3) _vdClamped = 3;
	float whiteness = (3 - _vdClamped) / 3.0f;
    float fogBrT = brr * (1 - whiteness) + whiteness;
    fogBr += (fogBrT - fogBr) * 0.01f;

    // Underground the background goes black (so the blue sky can't show
    // through seams in the terrain). Only count as underground when well
    // below the surface, not just under a leaf or an overhang, and fade in
    // and out over about half a second: switching it every frame made the
    // whole sky strobe when jumping or walking near trees.
    caveDarkO = caveDark;
    {
        Level* level = mc->level;
        Mob* p = mc->cameraTargetPlayer;
        float target = 0;
        if (!level->dimension->hasCeiling && !(mc->options.isFlying && mc->player->noPhysics)) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
            // gradual with the sky light reaching the head: none under trees
            // or overhangs (light 8+), full black deep in caves (light 0)
            (void) p;
            target = Level::fullbright ? 0 : (8 - headSky) / 8.0f;
            if (target < 0) target = 0;
#else
            int px = Mth::floor(p->x), pz = Mth::floor(p->z);
            int eyeY = Mth::floor(p->y + p->heightOffset * 0.5f);
            if (eyeY < level->getHeightmap(px, pz) - 4 && !level->isSkyLit(px, eyeY, pz))
                target = 1;
#endif
        }
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
        caveDark += (target - caveDark) * 0.06f;
#else
        caveDark += (target - caveDark) * 0.15f;
#endif
        if (std::abs(target - caveDark) < 0.001f) caveDark = target;
    }

    _tick++;

    itemInHandRenderer->tick();
//    if (mc->isRaining) tickRain();
}

/*private*/
void GameRenderer::setupClearColor(float a) {
    Level* level = mc->level;
    Mob* player = mc->cameraTargetPlayer;

    int _vd2 = mc->options.viewDistance & 7; if (_vd2 > 3) _vd2 = 3;
    float whiteness = 1.0f / (4 - _vd2);
    whiteness = 1 - (float) pow(whiteness, 0.25f);

    Vec3 skyColor = level->getSkyColor(mc->cameraTargetPlayer, a);
    float sr = (float) skyColor.x;
    float sg = (float) skyColor.y;
    float sb = (float) skyColor.z;

    Vec3 fogColor = level->getFogColor(a);
    fr = (float) fogColor.x;
    fg = (float) fogColor.y;
    fb = (float) fogColor.z;

    fr += (sr - fr) * whiteness;
    fg += (sg - fg) * whiteness;
    fb += (sb - fb) * whiteness;

    if (level->dimension->hasCeiling) {
        // no sky (nether): the background is the dimension's fog colour
        fr = (float) fogColor.x;
        fg = (float) fogColor.y;
        fb = (float) fogColor.z;
    }

    if (player->isUnderLiquid(Material::water)) {
        fr = 0.03f;
        fg = 0.12f;
        fb = 0.35f;
    } else if (player->isUnderLiquid(Material::lava)) {
        fr = 0.6f;
        fg = 0.1f;
        fb = 0.00f;
    }

    float brr = fogBrO + (fogBr - fogBrO) * a;
    if (!player->isUnderLiquid(Material::water) && !player->isUnderLiquid(Material::lava))
        brr *= 1 - (caveDarkO + (caveDark - caveDarkO) * a);   // underground: fade to black (see tick)
    fr *= brr;
    fg *= brr;
    fb *= brr;

    if (mc->options.anaglyph3d) {
        float frr = (fr * 30 + fg * 59 + fb * 11) / 100;
        float fgg = (fr * 30 + fg * 70) / (100);
        float fbb = (fr * 30 + fb * 70) / (100);

        fr = frr;
        fg = fgg;
        fb = fbb;
    }

    glClearColor(fr, fg, fb, 1.0f);
}

void GameRenderer::zoomRegion( float zoom, float xa, float ya )
{
	this->zoom = zoom;
	this->zoom_x = xa;
	this->zoom_y = ya;
}

void GameRenderer::unZoomRegion()
{
	zoom = 1;
}

void GameRenderer::setupGuiScreen( bool clearColorBuffer )
{
	int screenWidth = (int)(mc->width * Gui::InvGuiScale);
	int screenHeight = (int)(mc->height * Gui::InvGuiScale);

	// Setup GUI render mode
	GLbitfield clearBits = clearColorBuffer?
			GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT
		:	GL_DEPTH_BUFFER_BIT;

	glClear(clearBits);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity2();
#if defined(__APPLE__) && !defined(MACOS)
	// iOS: Use a smaller near/far ortho range that covers all blitOffset
	// z-values used by GUI elements (0 and -90).
	glOrthof(0, (GLfloat)screenWidth, (GLfloat)screenHeight, 0, -500.0f, 500.0f);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity2();
	// No translate needed — vertices at z=0 and blitOffset are within range
#else
	glOrthof(0, (GLfloat)screenWidth, (GLfloat)screenHeight, 0, 2000, 3000);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity2();
	glTranslatef2(0, 0, -2000);
#endif
}

/*private*/
void GameRenderer::renderItemInHand(float a, int eye) {
    glLoadIdentity2();
    if (mc->options.anaglyph3d) glTranslatef2((eye * 2 - 1) * 0.10f, 0, 0);

    glPushMatrix2();
    bobHurt(a);
    if (mc->options.bobView) bobView(a);

    if (mc->options.thirdPersonView == 0 && (mc->cameraTargetPlayer->isPlayer() && !((Player*)mc->cameraTargetPlayer)->isSleeping())) {
        if (!mc->options.hideGui) {
			float fov = getFov(a, false);
			if (fov != _setupCameraFov) {
				glMatrixMode(GL_PROJECTION);
				glLoadIdentity();
				gluPerspective(fov, mc->width / (float) mc->height, 0.05f, renderDistance);
				glMatrixMode(GL_MODELVIEW);
			}
            // no hand while no-clip flying through blocks (spectator style)
            bool clipping = mc->options.isFlying && mc->player->noPhysics && mc->player->isInWall();
            if (!clipping) itemInHandRenderer->render(a);
        }
    }

    glPopMatrix2();
    if (mc->options.thirdPersonView == 0 && (mc->cameraTargetPlayer->isPlayer() && !((Player*)mc->cameraTargetPlayer)->isSleeping())) {
        itemInHandRenderer->renderScreenEffect(a);
        bobHurt(a);
    }
    if (mc->options.bobView) bobView(a);
}

void GameRenderer::onGraphicsReset()
{
	if (itemInHandRenderer) itemInHandRenderer->onGraphicsReset();
}

void GameRenderer::saveMatrices()
{
	#if defined(RPI)
		return;
	#endif

	static bool saved = false;
	//if (saved) return;

	saved = true;

	glGetFloatv(GL_PROJECTION_MATRIX, lastProjMatrix);
	glGetFloatv(GL_MODELVIEW_MATRIX, lastModelMatrix);
}

void GameRenderer::prepareAndRenderClouds( LevelRenderer* levelRenderer, float a ) {
	//if(mc->options.isCloudsOn()) {
	TIMER_PUSH("clouds");
	glMatrixMode(GL_PROJECTION);
	glPushMatrix2();
	glLoadIdentity2();
	gluPerspective(_setupCameraFov = getFov(a, true), mc->width / (float) mc->height, 2, renderDistance * 512);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix2();
	setupFog(0);
	glDepthMask(false);
	glEnable2(GL_FOG);
	glFogf(GL_FOG_START, renderDistance  * 0.2f);
	glFogf(GL_FOG_END, renderDistance * 0.75f);
	levelRenderer->renderSky(a);
	glFogf(GL_FOG_START, renderDistance * 4.2f * 0.6f);
	glFogf(GL_FOG_END, renderDistance * 4.2f);
	levelRenderer->renderClouds(a);
	glFogf(GL_FOG_START, renderDistance  * 0.6f);
	glFogf(GL_FOG_END, renderDistance);
	glDisable2(GL_FOG);
	glDepthMask(true);
	setupFog(1);
	glPopMatrix2();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix2();
	glMatrixMode(GL_MODELVIEW);
	TIMER_POP();
	//}
}

// Rain (streaks) and snow (flakes) in the columns around the camera that are
// open to the sky, and lightning bolts: drawn, not textured.
static inline unsigned int weatherHash(int x, int z)
{
	unsigned int h = (unsigned int)(x * 73856093) ^ (unsigned int)(z * 19349663);
	h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
	return h;
}

static void weatherQuads(Tesselator& t, float x, float y0, float y1, float z, float w)
{
	t.vertex(x - w, y0, z); t.vertex(x + w, y0, z); t.vertex(x + w, y1, z); t.vertex(x - w, y1, z);
	t.vertex(x, y0, z - w); t.vertex(x, y0, z + w); t.vertex(x, y1, z + w); t.vertex(x, y1, z - w);
}

// Where rain and snow stop in a column: the top of the highest block that
// blocks movement, or liquid. (The heightmap is the top light-blocking block,
// which stairs, slabs, glass, fences and so on aren't, so weather fell
// straight through them.)
static float weatherTop(Level* level, int x, int z) {
	for (int y = Level::DEPTH - 1; y >= 0; --y) {
		const int id = level->getTile(x, y, z);
		if (id <= 0) continue;
		Tile* tile = Tile::tiles[id];
		if (!tile) continue;
		const Material* m = tile->material;
		if (!m->blocksMotion() && !m->isLiquid()) continue;
		if (tile == Tile::stoneSlabHalf && !(level->getData(x, y, z) & 8)) return y + 0.5f;
		return (float)(y + 1);
	}
	return 0;
}

void GameRenderer::renderWeather(float a)
{
	Level* level = mc->level;
	Mob* cam = mc->cameraTargetPlayer;
	if (!level || !cam || !level->hasWeather()) return;
	const float rain = level->getRainLevel(a);
	if (rain <= 0 && level->bolts.empty()) return;

	const float camX = cam->xOld + (cam->x - cam->xOld) * a;
	const float camY = cam->yOld + (cam->y - cam->yOld) * a;
	const float camZ = cam->zOld + (cam->z - cam->zOld) * a;
	const int px = Mth::floor(camX), py = Mth::floor(camY), pz = Mth::floor(camZ);
	const float time = (float)(level->getTime() % 24000) + a;

	glDisable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable2(GL_CULL_FACE);
	glDepthMask(GL_FALSE);
	Tesselator& t = Tesselator::instance;

	if (rain > 0) {
		const int R = 9;
		t.begin();
		for (int dz = -R; dz <= R; ++dz)
		for (int dx = -R; dx <= R; ++dx) {
			const int d2 = dx * dx + dz * dz;
			if (d2 > R * R) continue;
			const int x = px + dx, z = pz + dz;
			const float top = weatherTop(level, x, z);
			const float y0 = Mth::Max(top, (float)(py - R));
			const float y1 = Mth::Max(top, (float)(py + R));
			if (y1 <= y0) continue;
			const unsigned int h = weatherHash(x, z);
			const float fx = x + 0.15f + (h & 255) / 255.0f * 0.7f - camX;
			const float fz = z + 0.15f + ((h >> 8) & 255) / 255.0f * 0.7f - camZ;
			const float fade = rain * (1.0f - Mth::sqrt((float)d2) / (R + 1));
			const float phase = ((h >> 16) & 255) / 255.0f;
			if (level->isSnowyAt(x, z)) {
				// flakes: slow, swaying
				const float period = 2.0f;
				t.color(1.0f, 1.0f, 1.0f, 0.85f * fade);
				float yy = y1 - fmodf(time * 0.06f + phase * period, period);
				for (; yy > y0; yy -= period) {
					const float sway = Mth::sin(yy * 1.7f + time * 0.05f + phase * 6) * 0.25f;
					weatherQuads(t, fx + sway, yy - camY, yy + 0.07f - camY, fz, 0.035f);
				}
			} else {
				// streaks: fast
				const float period = 2.6f, len = 0.8f;
				t.color(0.55f, 0.62f, 0.85f, 0.45f * fade);
				float yy = y1 - fmodf(time * 0.85f + phase * period, period);
				for (; yy > y0; yy -= period) {
					const float b = Mth::Max(yy - len, y0);
					weatherQuads(t, fx, b - camY, yy - camY, fz, 0.02f);
				}
			}
		}
		t.draw();
	}

	if (!level->bolts.empty()) {
		glBlendFunc2(GL_SRC_ALPHA, GL_ONE);
		t.begin();
		for (unsigned int i = 0; i < level->bolts.size(); ++i) {
			const Level::Bolt& b = level->bolts[i];
			if (b.life < 4 && ((b.life + b.seed) & 1)) continue;   // flickers out
			Random r(b.seed);
			float x = b.x, z = b.z;
			for (float y = b.y + 120; y > b.y; y -= 6) {
				const float nx = x + (r.nextFloat() - 0.5f) * 3.0f, nz = z + (r.nextFloat() - 0.5f) * 3.0f;
				const float y0 = Mth::Max(y - 6, b.y);
				const float ex = y0 <= b.y ? b.x : nx, ez = y0 <= b.y ? b.z : nz;
				for (int glow = 0; glow < 2; ++glow) {
					const float w = glow ? 0.45f : 0.12f;
					t.color(0.85f, 0.88f, 1.0f, glow ? 0.25f : 0.9f);
					t.vertex(x - w - camX, y - camY, z - camZ); t.vertex(x + w - camX, y - camY, z - camZ);
					t.vertex(ex + w - camX, y0 - camY, ez - camZ); t.vertex(ex - w - camX, y0 - camY, ez - camZ);
					t.vertex(x - camX, y - camY, z - w - camZ); t.vertex(x - camX, y - camY, z + w - camZ);
					t.vertex(ex - camX, y0 - camY, ez + w - camZ); t.vertex(ex - camX, y0 - camY, ez - w - camZ);
				}
				x = ex; z = ez;
			}
		}
		t.draw();
		glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}

	glDepthMask(GL_TRUE);
	glEnable2(GL_CULL_FACE);
	glDisable2(GL_BLEND);
	glEnable2(GL_TEXTURE_2D);
	t.color(0xffffff);
}
