/*
===========================================================================

Return to Castle Wolfenstein single player GPL Source Code
Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. 

This file is part of the Return to Castle Wolfenstein single player GPL Source Code (RTCW SP Source Code).  

RTCW SP Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

RTCW SP Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with RTCW SP Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the RTCW SP Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the RTCW SP Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

// tr_shade.c

#include "tr_local.h"

/*

  THIS ENTIRE FILE IS BACK END

  This file deals with applying shaders to surface data in the tess struct.
*/

/*
================
R_ArrayElementDiscrete

This is just for OpenGL conformance testing, it should never be the fastest
================
*/
#ifndef USE_OPENGLES
static void APIENTRY R_ArrayElementDiscrete( GLint index ) {
	qglColor4ubv( tess.svars.colors[ index ] );
	if ( glState.currenttmu ) {
		qglMultiTexCoord2fARB( 0, tess.svars.texcoords[ 0 ][ index ][0], tess.svars.texcoords[ 0 ][ index ][1] );
		qglMultiTexCoord2fARB( 1, tess.svars.texcoords[ 1 ][ index ][0], tess.svars.texcoords[ 1 ][ index ][1] );
	} else {
		qglTexCoord2fv( tess.svars.texcoords[ 0 ][ index ] );
	}
	qglVertex3fv( tess.xyz[ index ] );
}
#endif

/*
===================
R_DrawStripElements

===================
*/
#ifdef USE_OPENGLES
#define MAX_INDEX 4096
glIndex_t sindexes[MAX_INDEX];
int num_sindexed;

void AddIndexe(GLint idx) {
	sindexes[num_sindexed++]=idx;
}
#endif

#ifndef USE_OPENGLES
static int c_vertexes;          // for seeing how long our average strips are
static int c_begins;
static void R_DrawStripElements( int numIndexes, const glIndex_t *indexes, void ( APIENTRY *element )( GLint ) ) {
	int i;
	int last[3] = { -1, -1, -1 };
	qboolean even;

	c_begins++;

	if ( numIndexes <= 0 ) {
		return;
	}

	qglBegin( GL_TRIANGLE_STRIP );

	// prime the strip
	element( indexes[0] );
	element( indexes[1] );
	element( indexes[2] );
	c_vertexes += 3;

	last[0] = indexes[0];
	last[1] = indexes[1];
	last[2] = indexes[2];

	even = qfalse;

	for ( i = 3; i < numIndexes; i += 3 )
	{
		// odd numbered triangle in potential strip
		if ( !even ) {
			// check previous triangle to see if we're continuing a strip
			if ( ( indexes[i + 0] == last[2] ) && ( indexes[i + 1] == last[1] ) ) {
				element( indexes[i + 2] );
				c_vertexes++;
				assert( indexes[i + 2] < tess.numVertexes );
				even = qtrue;
			}
			// otherwise we're done with this strip so finish it and start
			// a new one
			else
			{
				qglEnd();

				qglBegin( GL_TRIANGLE_STRIP );
				c_begins++;

				element( indexes[i + 0] );
				element( indexes[i + 1] );
				element( indexes[i + 2] );

				c_vertexes += 3;

				even = qfalse;
			}
		} else
		{
			// check previous triangle to see if we're continuing a strip
			if ( ( last[2] == indexes[i + 1] ) && ( last[0] == indexes[i + 0] ) ) {
				element( indexes[i + 2] );
				c_vertexes++;

				even = qfalse;
			}
			// otherwise we're done with this strip so finish it and start
			// a new one
			else
			{
				qglEnd();

				qglBegin( GL_TRIANGLE_STRIP );
				c_begins++;

				element( indexes[i + 0] );
				element( indexes[i + 1] );
				element( indexes[i + 2] );
				c_vertexes += 3;

				even = qfalse;
			}
		}

		// cache the last three vertices
		last[0] = indexes[i + 0];
		last[1] = indexes[i + 1];
		last[2] = indexes[i + 2];
	}

	qglEnd();
}
#endif // USE_OPENGLES


/*
==================
R_DrawElements

Optionally performs our own glDrawElements that looks for strip conditions
instead of using the single glDrawElements call that may be inefficient
without compiled vertex arrays.
==================
*/
void R_DrawElements( int numIndexes, const glIndex_t *indexes ) {
#ifdef USE_OPENGLES
	qglDrawElements( GL_TRIANGLES, 
						numIndexes,
						GL_INDEX_TYPE,
						indexes );
		return;
#else
	int primitives;

	primitives = r_primitives->integer;

	// default is to use triangles if compiled vertex arrays are present
	if ( primitives == 0 ) {
		if ( qglLockArraysEXT ) {
			primitives = 2;
		} else {
			primitives = 1;
		}
	}

	if ( primitives == 2 ) {
		qglDrawElements( GL_TRIANGLES,
						 numIndexes,
						 GL_INDEX_TYPE,
						 indexes );
		return;
	}

	if ( primitives == 1 ) {
		R_DrawStripElements( numIndexes,  indexes, qglArrayElement );
		return;
	}

	if ( primitives == 3 ) {
		R_DrawStripElements( numIndexes,  indexes, R_ArrayElementDiscrete );
		return;
	}

	// anything else will cause no drawing
#endif
}


/*
=============================================================

SURFACE SHADERS

=============================================================
*/

shaderCommands_t tess;
static qboolean setArraysOnce;

/*
=================
R_BindAnimatedImage

=================
*/
void R_BindAnimatedImage( textureBundle_t *bundle ) {
	int64_t index;

	if ( bundle->isVideoMap ) {
		ri.CIN_RunCinematic( bundle->videoMapHandle );
		ri.CIN_UploadCinematic( bundle->videoMapHandle );
		return;
	}

	if ( bundle->numImageAnimations <= 1 ) {
		if ( bundle->isLightmap && ( backEnd.refdef.rdflags & RDF_SNOOPERVIEW ) ) {
			GL_Bind( tr.whiteImage );
		} else {
			GL_Bind( bundle->image[0] );
		}
		return;
	}

	// it is necessary to do this messy calc to make sure animations line up
	// exactly with waveforms of the same frequency
	index = tess.shaderTime * bundle->imageAnimationSpeed * FUNCTABLE_SIZE;
	index >>= FUNCTABLE_SIZE2;

	if ( index < 0 ) {
		index = 0;  // may happen with shader time offsets
	}

	// Windows x86 doesn't load renderer DLL with 64 bit modulus
	//index %= bundle->numImageAnimations;
	while ( index >= bundle->numImageAnimations ) {
		index -= bundle->numImageAnimations;
	}

	if ( bundle->isLightmap && ( backEnd.refdef.rdflags & RDF_SNOOPERVIEW ) ) {
		GL_Bind( tr.whiteImage );
	} else {
		GL_Bind( bundle->image[ index ] );
	}
}

/*
================
DrawTris

Draws triangle outlines for debugging
================
*/
static void DrawTris( shaderCommands_t *input ) {
	GL_Bind( tr.whiteImage );
	qglColor3f( 1,1,1 );

	GL_State( GLS_POLYMODE_LINE | GLS_DEPTHMASK_TRUE );

	if ( r_showtris->integer == 1 ) {
		qglDepthRange( 0, 0 );
	}

	qglDisableClientState( GL_COLOR_ARRAY );
	qglDisableClientState( GL_TEXTURE_COORD_ARRAY );

	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz ); // padded for SIMD

	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

#ifdef USE_OPENGLES
	qglDrawElements( GL_LINE_STRIP, 
					input->numIndexes,
					GL_INDEX_TYPE,
					input->indexes );
#else
	R_DrawElements( input->numIndexes, input->indexes );
#endif

	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}
	qglDepthRange( 0, 1 );
}


/*
================
DrawNormals

Draws vertex normals for debugging
================
*/
static void DrawNormals( shaderCommands_t *input ) {
	int i;
	vec3_t temp;

	GL_Bind( tr.whiteImage );
	qglColor3f( 1,1,1 );

	if ( r_shownormals->integer == 1 ) {
		qglDepthRange( 0, 0 );  // never occluded
	}
	GL_State( GLS_POLYMODE_LINE | GLS_DEPTHMASK_TRUE );

#ifdef USE_OPENGLES
	vec3_t vtx[2];
	//*TODO* save states for texture & color array
#else
	qglBegin( GL_LINES );
#endif
	for ( i = 0 ; i < input->numVertexes ; i++ ) {
#ifndef USE_OPENGLES
		qglVertex3fv( input->xyz[i] );
#endif
		VectorMA( input->xyz[i], 2, input->normal[i], temp );
#ifdef USE_OPENGLES
		memcpy(vtx, input->xyz[i], sizeof(GLfloat)*3);
		memcpy(vtx+1, temp, sizeof(GLfloat)*3);
		qglVertexPointer (3, GL_FLOAT, 16, vtx);
		qglDrawArrays(GL_LINES, 0, 2);
#else
		qglVertex3fv( temp );
#endif
	}
#ifdef USE_OPENGLES
	//*TODO* restaure state for texture & color
#else
	qglEnd();
#endif

	qglDepthRange( 0, 1 );
}

/*
==============
RB_BeginSurface

We must set some things up before beginning any tesselation,
because a surface may be forced to perform a RB_End due
to overflow.
==============
*/
void RB_BeginSurface( shader_t *shader, int fogNum ) {

	shader_t *state = ( shader->remappedShader ) ? shader->remappedShader : shader;

	tess.ATI_tess = qfalse;     //----(SA)	added
	tess.numIndexes = 0;
	tess.numVertexes = 0;
	tess.shader = state;
	tess.fogNum = fogNum;
	tess.dlightBits = 0;        // will be OR'd in by surface functions
	tess.xstages = state->stages;
	tess.numPasses = state->numUnfoggedPasses;
	tess.currentStageIteratorFunc = state->optimalStageIteratorFunc;

	tess.shaderTime = backEnd.refdef.floatTime - tess.shader->timeOffset;
	if ( tess.shader->clampTime && tess.shaderTime >= tess.shader->clampTime ) {
		tess.shaderTime = tess.shader->clampTime;
	}
	// done.
}

/*
===================
DrawMultitextured

output = t0 * t1 or t0 + t1

t0 = most upstream according to spec
t1 = most downstream according to spec
===================
*/
static void DrawMultitextured( shaderCommands_t *input, int stage ) {
	shaderStage_t   *pStage;

	pStage = tess.xstages[stage];

	// Ridah
	if ( tess.shader->noFog && pStage->isFogged ) {
		R_FogOn();
	} else if ( tess.shader->noFog && !pStage->isFogged ) {
		R_FogOff(); // turn it back off
	} else if ( backEnd.projection2D ) {
		R_FogOff();
	} else {    // make sure it's on
		R_FogOn();
	}
	// done.

	GL_State( pStage->stateBits );

	// this is an ugly hack to work around a GeForce driver
	// bug with multitexture and clip planes
#ifndef USE_OPENGLES
	if ( backEnd.viewParms.isPortal ) {
		qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
	}
#endif

	//
	// base
	//
	GL_SelectTexture( 0 );
	qglTexCoordPointer( 2, GL_FLOAT, 0, input->svars.texcoords[0] );
	R_BindAnimatedImage( &pStage->bundle[0] );

	//
	// lightmap/secondary pass
	//
	GL_SelectTexture( 1 );
	qglEnable( GL_TEXTURE_2D );
	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );

	if ( r_lightmap->integer ) {
		GL_TexEnv( GL_REPLACE );
	} else {
		GL_TexEnv( tess.shader->multitextureEnv );
	}

	qglTexCoordPointer( 2, GL_FLOAT, 0, input->svars.texcoords[1] );

	R_BindAnimatedImage( &pStage->bundle[1] );

	R_DrawElements( input->numIndexes, input->indexes );

	//
	// disable texturing on TEXTURE1, then select TEXTURE0
	//
	//qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
	qglDisable( GL_TEXTURE_2D );

	GL_SelectTexture( 0 );
}


/*
===================
ProjectDlightTexture

Perform dynamic lighting with another rendering pass
===================
*/
static void ProjectDlightTexture_scalar( void ) {
	int		i, l;
	vec3_t	origin;
	float	*texCoords;
	byte	*colors;
	static  byte	clipBits[SHADER_MAX_VERTEXES];
	static  float	texCoordsArray[SHADER_MAX_VERTEXES][2];
	static  byte	colorArray[SHADER_MAX_VERTEXES][4];
	static  glIndex_t	hitIndexes[SHADER_MAX_INDEXES];
	int		numIndexes;
	float	scale;
	float	radius;
	vec3_t	floatColor; // RGB in 0..255 space
	float	modulate = 0.0f;

	// flashlight
	float *falloffCoords;
	float *spotCoords;
	static float falloffCoordsArray[SHADER_MAX_VERTEXES][2];
	static float spotCoordsArray[SHADER_MAX_VERTEXES][4];
	qboolean baseTexCoordsComputed = qfalse;
	shaderStage_t *albedoStage = NULL;
	qboolean albedoStageResolved = qfalse;
	qboolean spotPerPixel = qfalse;

	if ( !backEnd.refdef.num_dlights ) {
		return;
	}

	if ( backEnd.refdef.rdflags & RDF_SNOOPERVIEW ) {  // no dlights for snooper
		return;
	}

	for ( l = 0 ; l < backEnd.refdef.num_dlights ; l++ ) {
		dlight_t	*dl;

		if ( !( tess.dlightBits & ( 1u << l ) ) ) { // flashlight
			continue;	// this surface definitely doesn't have any of this light
		}
		texCoords = texCoordsArray[0];
		falloffCoords = falloffCoordsArray[0];
		spotCoords = spotCoordsArray[0];
		colors = colorArray[0];
		spotPerPixel = qfalse;

		dl = &backEnd.refdef.dlights[l];
		VectorCopy( dl->transformed, origin );
		radius = dl->radiusLocal; // flashlight: local-space radius
		scale = 1.0f / radius;

		// --- GOTHIC & GREYSCALE (independent) ---
		{
			const int      gothicMode = ( r_gothic ) ? r_gothic->integer : 0; // 0=off, 1=pure red, 2=original red
			const qboolean gsInt      = r_greyscale->integer ? qtrue : qfalse;
			const float    gsValue    = r_greyscale->value;
			const qboolean gsActive   = ( gsInt || (gsValue > 0.0f) ) ? qtrue : qfalse;

			// Original dlight color in bytes for dominance test / luma
			byte srcR = (byte)Com_Clamp( 0, 255, dl->color[0] * 255.0f );
			byte srcG = (byte)Com_Clamp( 0, 255, dl->color[1] * 255.0f );
			byte srcB = (byte)Com_Clamp( 0, 255, dl->color[2] * 255.0f );

			if ( gothicMode ) {
				// Red override if original light is red-dominant
				if ( IsRedDominant( srcR, srcG, srcB ) ) {
					if ( gothicMode == 2 ) {
						floatColor[0] = (float)srcR;   // original red intensity
					} else {
						floatColor[0] = 255.0f;        // pure red
					}
					floatColor[1] = 0.0f;
					floatColor[2] = 0.0f;
				} else {
					// Non-red light: grayscale baseline
					float luma = (float)LUMA( srcR, srcG, srcB );
					if ( gsInt ) {
						floatColor[0] = luma;
						floatColor[1] = luma;
						floatColor[2] = luma;
					} else if ( gsValue > 0.0f ) {
						// partial desat if r_greyscale has a value
						float rIn = (float)srcR, gIn = (float)srcG, bIn = (float)srcB;
						floatColor[0] = LERP( rIn, luma, gsValue );
						floatColor[1] = LERP( gIn, luma, gsValue );
						floatColor[2] = LERP( bIn, luma, gsValue );
					} else {
						// gothic alone → full luma baseline
						floatColor[0] = luma;
						floatColor[1] = luma;
						floatColor[2] = luma;
					}
				}
			} else if ( gsActive ) {
				// Greyscale only (original behavior)
				float luma = (float)LUMA( srcR, srcG, srcB );
				if ( gsInt ) {
					floatColor[0] = luma;
					floatColor[1] = luma;
					floatColor[2] = luma;
				} else {
					float rIn = (float)srcR, gIn = (float)srcG, bIn = (float)srcB;
					floatColor[0] = LERP( rIn, luma, gsValue );
					floatColor[1] = LERP( gIn, luma, gsValue );
					floatColor[2] = LERP( bIn, luma, gsValue );
				}
			} else {
				// Neither gothic nor greyscale → original dlight color
				floatColor[0] = dl->color[0] * 255.0f;
				floatColor[1] = dl->color[1] * 255.0f;
				floatColor[2] = dl->color[2] * 255.0f;
			}
		}
		// --- END GOTHIC & GREYSCALE ---

		// flashlight
		if ( dl->spot ) {
			vec3_t	axis, upRef, right, upVec, toVertex, dist, toView;
			vec3_t	viewOriginLocal, viewFwdLocal;
			float	cosInner, cosOuter;
			qboolean	usePerPixel;

			cosInner = dl->cosInner;
			cosOuter = dl->cosOuter;

			// per-pixel spotlight requires 3 texture units, an additive light,
			// valid lookup images and a bounded cone (cosOuter > 0)
			usePerPixel = ( dl->additive &&
							qglActiveTextureARB &&
							glConfig.numTextureUnits >= 3 &&
							tr.spotImage && tr.spotFalloffImage &&
							radius > 1e-6f &&
							cosOuter > 1e-4f ) ? qtrue : qfalse;

			// Build an orthonormal basis around the light axis in local space.
			VectorCopy( dl->transformedDir, axis );
			if ( VectorNormalize( axis ) < 1e-6f ) {
				// degenerate direction: every vertex is outside the cone
				for ( i = 0 ; i < tess.numVertexes ; i++, texCoords += 2, colors += 4 ) {
					backEnd.pc.c_dlightVertexes++;
					clipBits[i] = 63;
					texCoords[0] = 0.5f;
					texCoords[1] = 0.5f;
					colors[0] = 0;
					colors[1] = 0;
					colors[2] = 0;
					colors[3] = 255;
				}
			} else {
				if ( axis[2] > -0.999f && axis[2] < 0.999f ) {
					VectorSet( upRef, 0.0f, 0.0f, 1.0f );
				} else {
					VectorSet( upRef, 1.0f, 0.0f, 0.0f );
				}
				CrossProduct( axis, upRef, right );
				VectorNormalize( right );
				CrossProduct( right, axis, upVec );

				if ( usePerPixel ) {
					vec3_t	viewDelta;
					float	axisScale[3];

					// per-surface view origin and view forward in this surface's local
					// space, normalized exactly like R_TransformDlights (inverse squared
					// axis length), so w below is the depth GL interpolates perspective
					// correction with.  Do not use backEnd.or.viewOrigin: it assumes a
					// single axis length and does not match dl->transformed.
					for ( i = 0; i < 3; i++ ) {
						float len = VectorLength( backEnd.or.axis[i] );
						axisScale[i] = ( len > 1e-6f ) ? ( 1.0f / ( len * len ) ) : 0.0f;
					}
					VectorSubtract( backEnd.viewParms.or.origin, backEnd.or.origin, viewDelta );
					for ( i = 0; i < 3; i++ ) {
						viewOriginLocal[i] = DotProduct( viewDelta, backEnd.or.axis[i] ) * axisScale[i];
						viewFwdLocal[i] = DotProduct( backEnd.viewParms.or.axis[0], backEnd.or.axis[i] ) * axisScale[i];
					}
					if ( VectorNormalize( viewFwdLocal ) < 1e-6f ) {
						// degenerate view forward in local space: fall back to the old per-vertex spot path
						usePerPixel = qfalse;
					}
				}

				if ( usePerPixel ) {
					float	cosClamped = cosOuter;
					float	tanOuter;
					float	startRadiusLocal = dl->startRadiusLocal;
					// distance profile parameters: beta (axial <-> euclidean blend)
					// and k (off-axis boost); clamped below as a fallback
					float	rayFalloffBeta = ( r_flashlightRayFalloff ) ? r_flashlightRayFalloff->value : 1.0f;
					float	offAxisBoost = ( r_flashlightOffAxisBoost ) ? r_flashlightOffAxisBoost->value : 0.6f;

					if ( cosClamped > 1.0f ) {
						cosClamped = 1.0f;
					}
					tanOuter = ( float )sqrt( 1.0f - cosClamped * cosClamped ) / cosClamped;
					if ( tanOuter < 1e-4f ) {
						tanOuter = 1e-4f;
					}

					// clamp the distance profile parameters as a fallback in case the
					// cvar range check was bypassed
					if ( rayFalloffBeta < 0.0f ) {
						rayFalloffBeta = 0.0f;
					} else if ( rayFalloffBeta > 1.0f ) {
						rayFalloffBeta = 1.0f;
					}
					if ( offAxisBoost < 0.0f ) {
						offAxisBoost = 0.0f;
					} else if ( offAxisBoost > 4.0f ) {
						offAxisBoost = 4.0f;
					}
					spotPerPixel = qtrue;

					for ( i = 0 ; i < tess.numVertexes ; i++, colors += 4, falloffCoords += 2, spotCoords += 4 ) {
						int		clip = 0;
						float	z, w, q;
						float	len, cosA, boost, rayLen, effLen;

						VectorSubtract( tess.xyz[i], origin, toVertex );
						backEnd.pc.c_dlightVertexes++;

						z = DotProduct( toVertex, axis );
						if ( z <= 0.0f ) {
							clip = 1;		// behind the light (cull only if all 3)
						} else if ( z > radius ) {
							clip = 2;		// beyond the radius (cull only if all 3)
						}

						// view depth of this vertex: the denominator GL uses for
						// perspective-correct interpolation of the lookup coordinates
						VectorSubtract( tess.xyz[i], viewOriginLocal, toView );
						w = DotProduct( toView, viewFwdLocal );

						// unit 1: 4-component homogeneous angular cone projection.
						// s, t and q are all affine in the vertex position, so GL's
						// perspective-correct interpolation reproduces them exactly
						// and the hardware divide (s/q, t/q) gives the exact per-pixel
						// cone lookup for the frustum R(w) = startRadiusLocal + w * tanOuter.
						q = startRadiusLocal + w * tanOuter;
						if ( fabs( q ) < 1e-6f ) {
							q = 1e-6f;
						}
						spotCoords[0] = 0.5f * q + 0.5f * DotProduct( toVertex, right );
						spotCoords[1] = 0.5f * q + 0.5f * DotProduct( toVertex, upVec );
						spotCoords[2] = 0.0f;
						spotCoords[3] = q;

						// unit 2: 2D distance falloff profile.
						// u (falloffCoords[0]) stays the axial gate: affine in z and
						// interpolated exactly.  z <= 0 lands in the dead zone
						// (u <= 0.5) and z >= radius clamps to u >= 1.
						// v (falloffCoords[1]) is the range-window coordinate: euclidean
						// length, boosted off-axis, blended with axial z by beta.  Not
						// clamped here: values outside [0,1] are handled by CLAMPTOEDGE
						// and the u gate.
						len = ( float )sqrt( DotProduct( toVertex, toVertex ) );
						if ( len <= 1e-6f ) {
							cosA = 1.0f;
						} else {
							cosA = z / len;
							if ( cosA < -1.0f ) {
								cosA = -1.0f;
							} else if ( cosA > 1.0f ) {
								cosA = 1.0f;
							}
						}
						boost = 1.0f + offAxisBoost * ( 1.0f - cosA );
						rayLen = len * boost;
						effLen = z + rayFalloffBeta * ( rayLen - z );
						falloffCoords[0] = 0.5f + 0.5f * ( z / radius );
						falloffCoords[1] = effLen / radius;

						clipBits[i] = ( byte )clip;

						// vertex color carries only the light color
						colors[0] = ri.ftol( floatColor[0] );
						colors[1] = ri.ftol( floatColor[1] );
						colors[2] = ri.ftol( floatColor[2] );
						colors[3] = 255;
					}
				} else {
					// legacy per-vertex spot path (fallback when < 3 texture units,
					// no multitexture, non-additive spot, or degenerate cone)
					for ( i = 0 ; i < tess.numVertexes ; i++, texCoords += 2, colors += 4 ) {
						int		clip = 0;
						float	spot = 0.0f;
						float	len, cosA, d2;

						VectorSubtract( tess.xyz[i], origin, toVertex );
						VectorSubtract( origin, tess.xyz[i], dist );

						backEnd.pc.c_dlightVertexes++;
						modulate = 0.0f;

						d2 = DotProduct( toVertex, toVertex );
						len = ( float )sqrt( d2 );

						// cookie projection along the light axis (written for every
						// vertex so triangles crossing the cone edge stay valid)
						texCoords[0] = 0.5f + DotProduct( toVertex, right ) * scale;
						texCoords[1] = 0.5f + DotProduct( toVertex, upVec ) * scale;

						// keep the existing back-face clip logic for spot lights too
						if ( !r_dlightBacks->integer &&
							( dist[0] * tess.normal[i][0] +
							  dist[1] * tess.normal[i][1] +
							  dist[2] * tess.normal[i][2] ) < 0.0f ) {
							clip = 63;
						} else if ( len < 1e-6f ) {
							// vertex at the light origin: treat as outside the cone
							clip = 63;
						} else {
							cosA = DotProduct( toVertex, axis ) / len;
							if ( cosA <= cosOuter || len > radius ) {
								// outside the cone or beyond the light radius
								clip = 63;
								spot = 0.0f;
							} else {
								if ( cosA >= cosInner ) {
									spot = 1.0f;
								} else {
									float denom = cosInner - cosOuter;
									if ( denom > 1e-6f ) {
										spot = ( cosA - cosOuter ) / denom;
										if ( spot < 0.0f ) {
											spot = 0.0f;
										} else if ( spot > 1.0f ) {
											spot = 1.0f;
										}
									} else {
										spot = 0.0f;
									}
								}

								if ( texCoords[0] < 0.0f ) {
									clip |= 1;
								} else if ( texCoords[0] > 1.0f ) {
									clip |= 2;
								}
								if ( texCoords[1] < 0.0f ) {
									clip |= 4;
								} else if ( texCoords[1] > 1.0f ) {
									clip |= 8;
								}

								// distance attenuation based on euclidean distance
								if ( len < radius * 0.5f ) {
									modulate = 1.0f;
								} else {
									modulate = 2.0f * ( radius - len ) * scale;
								}
							}
						}
						clipBits[i] = clip;

						colors[0] = ri.ftol( floatColor[0] * modulate * spot );
						colors[1] = ri.ftol( floatColor[1] * modulate * spot );
						colors[2] = ri.ftol( floatColor[2] * modulate * spot );
						colors[3] = 255;
					}
				}
			}
		} else {
			for ( i = 0 ; i < tess.numVertexes ; i++, texCoords += 2, colors += 4 ) {
				int		clip = 0;
				vec3_t	dist;
				
				VectorSubtract( origin, tess.xyz[i], dist );

				backEnd.pc.c_dlightVertexes++;

				texCoords[0] = 0.5f + dist[0] * scale;
				texCoords[1] = 0.5f + dist[1] * scale;

				if( !r_dlightBacks->integer &&
						// dist . tess.normal[i]
						( dist[0] * tess.normal[i][0] +
						dist[1] * tess.normal[i][1] +
						dist[2] * tess.normal[i][2] ) < 0.0f ) {
					clip = 63;
				} else {
					if ( texCoords[0] < 0.0f ) {
						clip |= 1;
					} else if ( texCoords[0] > 1.0f ) {
						clip |= 2;
					}
					if ( texCoords[1] < 0.0f ) {
						clip |= 4;
					} else if ( texCoords[1] > 1.0f ) {
						clip |= 8;
					}

					// modulate the strength based on the height and color
					if ( dist[2] > radius ) {
						clip |= 16;
						modulate = 0.0f;
					} else if ( dist[2] < -radius ) {
						clip |= 32;
						modulate = 0.0f;
					} else {
						dist[2] = Q_fabs(dist[2]);
						if ( dist[2] < radius * 0.5f ) {
							modulate = 1.0f;
						} else {
							modulate = 2.0f * (radius - dist[2]) * scale;
						}
					}
				}
				clipBits[i] = clip;

				colors[0] = ri.ftol(floatColor[0] * modulate);
				colors[1] = ri.ftol(floatColor[1] * modulate);
				colors[2] = ri.ftol(floatColor[2] * modulate);
				colors[3] = 255;
			}
		}

		// build a list of triangles that need light
		numIndexes = 0;
		for ( i = 0 ; i < tess.numIndexes ; i += 3 ) {
			int		a, b, c;

			a = tess.indexes[i];
			b = tess.indexes[i+1];
			c = tess.indexes[i+2];
			if ( clipBits[a] & clipBits[b] & clipBits[c] ) {
				continue;	// not lighted
			}
			hitIndexes[numIndexes] = a;
			hitIndexes[numIndexes+1] = b;
			hitIndexes[numIndexes+2] = c;
			numIndexes += 3;
		}

		if ( !numIndexes ) {
			continue;
		}

		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		qglTexCoordPointer( 2, GL_FLOAT, 0, texCoordsArray[0] );

		qglEnableClientState( GL_COLOR_ARRAY );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, colorArray );

		//----(SA) creating dlight shader to allow for special blends or alternate dlight texture
		{
			shader_t *dls = dl->dlshader;
			if ( dls ) {
				for ( i = 0; i < dls->numUnfoggedPasses; i++ ) {
					shaderStage_t *stage = dls->stages[i];
					R_BindAnimatedImage( &dls->stages[i]->bundle[0] );
					GL_State( stage->stateBits | GLS_DEPTHFUNC_EQUAL );
					R_DrawElements( numIndexes, hitIndexes );
					backEnd.pc.c_totalIndexes += numIndexes;
					backEnd.pc.c_dlightIndexes += numIndexes;
				}
			} else {
				// additive dlights modulate the cookie with the surface's diffuse
				// albedo; pick that stage once per surface and skip this light when
				// the shader has none (no white fallback, which washes surfaces out)
				if ( dl->additive ) {
					if ( !albedoStageResolved ) {
						albedoStage = RB_FlashlightSelectAlbedoStage();
						albedoStageResolved = qtrue;
					}
					if ( !albedoStage ) {
						continue;
					}
				}

				R_FogOff();

				GL_Bind( tr.dlightImage );

				// flashlight
				if ( dl->additive ) {
					// additive dlight (flashlight): dst = dst + src, so surfaces that are
					// already dark get lit as well.  GLS_DEPTHFUNC_EQUAL so alpha tested
					// surfaces don't add light where they aren't rendered
					//
					// modulate the light cookie with the surface's base diffuse texture so
					// the added light is albedo * cookie * lightColor instead of just
					// cookie * lightColor, which washed the framebuffer out to white.
					if ( spotPerPixel ) {
						// unit 0: surface diffuse albedo stage (chosen by
						// RB_FlashlightSelectAlbedoStage; never tr.whiteImage)
						GL_SelectTexture( 0 );
						R_BindAnimatedImage( &albedoStage->bundle[0] );
						GL_TexEnv( GL_MODULATE );
						qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
						if ( !baseTexCoordsComputed ) {
							RB_FlashlightComputeStageTexCoords( albedoStage );
							baseTexCoordsComputed = qtrue;
						}
						qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.texcoords[0] );

						// unit 1: angular spotlight profile
						GL_SelectTexture( 1 );
						qglEnable( GL_TEXTURE_2D );
						GL_TexEnv( GL_MODULATE );
						GL_Bind( tr.spotImage );
						qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
						qglTexCoordPointer( 4, GL_FLOAT, 0, spotCoordsArray[0] );

						// unit 2: axial distance falloff curve
						GL_SelectTexture( 2 );
						qglEnable( GL_TEXTURE_2D );
						GL_TexEnv( GL_MODULATE );
						GL_Bind( tr.spotFalloffImage );
						qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
						qglTexCoordPointer( 2, GL_FLOAT, 0, falloffCoordsArray[0] );

						GL_State( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE | GLS_DEPTHFUNC_EQUAL );
						R_DrawElements( numIndexes, hitIndexes );
						backEnd.pc.c_totalIndexes += numIndexes;
						backEnd.pc.c_dlightIndexes += numIndexes;

						// disable unit 2 and unit 1, then return to unit 0
						GL_SelectTexture( 2 );
						qglDisable( GL_TEXTURE_2D );
						qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
						GL_SelectTexture( 1 );
						qglDisable( GL_TEXTURE_2D );
						qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
						GL_SelectTexture( 0 );
						GL_TexEnv( GL_MODULATE );
					} else if ( qglActiveTextureARB ) {
						// unit 0: surface diffuse albedo stage (chosen by
						// RB_FlashlightSelectAlbedoStage; never tr.whiteImage)
						GL_SelectTexture( 0 );
						R_BindAnimatedImage( &albedoStage->bundle[0] );
						GL_TexEnv( GL_MODULATE );
						qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
						// the albedo stage's real texture coordinates (tcGen + tcMods),
						// computed once per surface so the light modulation lines up with
						// the albedo stage's image
						if ( !baseTexCoordsComputed ) {
							RB_FlashlightComputeStageTexCoords( albedoStage );
							baseTexCoordsComputed = qtrue;
						}
						qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.texcoords[0] );

						// unit 1: projected light cookie
						GL_SelectTexture( 1 );
						qglEnable( GL_TEXTURE_2D );
						GL_TexEnv( GL_MODULATE );
						GL_Bind( tr.dlightImage );
						qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
						qglTexCoordPointer( 2, GL_FLOAT, 0, texCoordsArray[0] );

						GL_State( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE | GLS_DEPTHFUNC_EQUAL );
						R_DrawElements( numIndexes, hitIndexes );
						backEnd.pc.c_totalIndexes += numIndexes;
						backEnd.pc.c_dlightIndexes += numIndexes;

						// disable texturing on TEXTURE1, then select TEXTURE0
						qglDisable( GL_TEXTURE_2D );
						qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
						GL_SelectTexture( 0 );
						GL_TexEnv( GL_MODULATE );
					} else {
						// no multitexture: plain additive cookie (old behavior)
						GL_State( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE | GLS_DEPTHFUNC_EQUAL );
						R_DrawElements( numIndexes, hitIndexes );
						backEnd.pc.c_totalIndexes += numIndexes;
						backEnd.pc.c_dlightIndexes += numIndexes;
					}
				} else {
					// include GLS_DEPTHFUNC_EQUAL so alpha tested surfaces don't add light
					// where they aren't rendered
					GL_State( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ONE | GLS_DEPTHFUNC_EQUAL );
					R_DrawElements( numIndexes, hitIndexes );
					backEnd.pc.c_totalIndexes += numIndexes;
					backEnd.pc.c_dlightIndexes += numIndexes;

					// Ridah, overdraw lights several times, rather than sending multiple lights through
					for ( i = 0; i < dl->overdraw; i++ ) {
						R_DrawElements( numIndexes, hitIndexes );
						backEnd.pc.c_totalIndexes += numIndexes;
						backEnd.pc.c_dlightIndexes += numIndexes;
					}
				}

				R_FogOn();
			}
		}
	}
}


static void ProjectDlightTexture( void ) {
#if idppc_altivec
	if (com_altivec->integer) {
		// must be in a separate translation unit or G3 systems will crash.
		ProjectDlightTexture_altivec();
		return;
	}
#endif
	ProjectDlightTexture_scalar();
}


/*
===================
RB_FogPass

Blends a fog texture on top of everything else
===================
*/
static void RB_FogPass( void ) {
	fog_t       *fog;
	int i;

	if ( tr.refdef.rdflags & RDF_SNOOPERVIEW ) { // no fog pass in snooper
		return;
	}

	qglEnableClientState( GL_COLOR_ARRAY );
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );

	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
	qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.texcoords[0] );

	fog = tr.world->fogs + tess.fogNum;

	for ( i = 0; i < tess.numVertexes; i++ ) {
		*( int * )&tess.svars.colors[i] = fog->colorInt;
	}

	RB_CalcFogTexCoords( ( float * ) tess.svars.texcoords[0] );

	GL_Bind( tr.fogImage );

	if ( tess.shader->fogPass == FP_EQUAL ) {
		GL_State( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA | GLS_DEPTHFUNC_EQUAL );
	} else {
		GL_State( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	}

	R_DrawElements( tess.numIndexes, tess.indexes );
}

/*
===============
ComputeColors
===============
*/
static void ComputeColors( shaderStage_t *pStage ) {
	int i;

	//
	// rgbGen
	//
	switch ( pStage->rgbGen )
	{
	case CGEN_IDENTITY:
		memset( tess.svars.colors, 0xff, tess.numVertexes * 4 );
		break;
	default:
	case CGEN_IDENTITY_LIGHTING:
		memset( tess.svars.colors, tr.identityLightByte, tess.numVertexes * 4 );
		break;
	case CGEN_LIGHTING_DIFFUSE:
		RB_CalcDiffuseColor( ( unsigned char * ) tess.svars.colors );
		break;
	case CGEN_EXACT_VERTEX:
		memcpy( tess.svars.colors, tess.vertexColors, tess.numVertexes * sizeof( tess.vertexColors[0] ) );
		break;
	case CGEN_CONST:
		for ( i = 0; i < tess.numVertexes; i++ ) {
			*(int *)tess.svars.colors[i] = *(int *)pStage->constantColor;
		}
		break;
	case CGEN_VERTEX:
		if ( tr.identityLight == 1 ) {
			memcpy( tess.svars.colors, tess.vertexColors, tess.numVertexes * sizeof( tess.vertexColors[0] ) );
		} else
		{
			for ( i = 0; i < tess.numVertexes; i++ )
			{
				tess.svars.colors[i][0] = tess.vertexColors[i][0] * tr.identityLight;
				tess.svars.colors[i][1] = tess.vertexColors[i][1] * tr.identityLight;
				tess.svars.colors[i][2] = tess.vertexColors[i][2] * tr.identityLight;
				tess.svars.colors[i][3] = tess.vertexColors[i][3];
			}
		}
		break;
	case CGEN_ONE_MINUS_VERTEX:
		if ( tr.identityLight == 1 ) {
			for ( i = 0; i < tess.numVertexes; i++ )
			{
				tess.svars.colors[i][0] = 255 - tess.vertexColors[i][0];
				tess.svars.colors[i][1] = 255 - tess.vertexColors[i][1];
				tess.svars.colors[i][2] = 255 - tess.vertexColors[i][2];
			}
		} else
		{
			for ( i = 0; i < tess.numVertexes; i++ )
			{
				tess.svars.colors[i][0] = ( 255 - tess.vertexColors[i][0] ) * tr.identityLight;
				tess.svars.colors[i][1] = ( 255 - tess.vertexColors[i][1] ) * tr.identityLight;
				tess.svars.colors[i][2] = ( 255 - tess.vertexColors[i][2] ) * tr.identityLight;
			}
		}
		break;
	case CGEN_FOG:
	{
		fog_t       *fog;

		fog = tr.world->fogs + tess.fogNum;

		for ( i = 0; i < tess.numVertexes; i++ ) {
			*( int * )&tess.svars.colors[i] = fog->colorInt;
		}
	}
	break;
	case CGEN_WAVEFORM:
		RB_CalcWaveColor( &pStage->rgbWave, ( unsigned char * ) tess.svars.colors );
		break;
	case CGEN_ENTITY:
		RB_CalcColorFromEntity( ( unsigned char * ) tess.svars.colors );
		break;
	case CGEN_ONE_MINUS_ENTITY:
		RB_CalcColorFromOneMinusEntity( ( unsigned char * ) tess.svars.colors );
		break;
	}

	//
	// alphaGen
	//
	switch ( pStage->alphaGen )
	{
	case AGEN_SKIP:
		break;
	case AGEN_IDENTITY:
		if ( pStage->rgbGen != CGEN_IDENTITY ) {
			if ( ( pStage->rgbGen == CGEN_VERTEX && tr.identityLight != 1 ) ||
				 pStage->rgbGen != CGEN_VERTEX ) {
				for ( i = 0; i < tess.numVertexes; i++ ) {
					tess.svars.colors[i][3] = 0xff;
				}
			}
		}
		break;
	case AGEN_CONST:
		if ( pStage->rgbGen != CGEN_CONST ) {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.colors[i][3] = pStage->constantColor[3];
			}
		}
		break;
	case AGEN_WAVEFORM:
		RB_CalcWaveAlpha( &pStage->alphaWave, ( unsigned char * ) tess.svars.colors );
		break;
	case AGEN_LIGHTING_SPECULAR:
		RB_CalcSpecularAlpha( ( unsigned char * ) tess.svars.colors );
		break;
	case AGEN_ENTITY:
		RB_CalcAlphaFromEntity( ( unsigned char * ) tess.svars.colors );
		break;
	case AGEN_ONE_MINUS_ENTITY:
		RB_CalcAlphaFromOneMinusEntity( ( unsigned char * ) tess.svars.colors );
		break;
	case AGEN_NORMALZFADE:
	{
		float alpha, range, lowest, highest, dot;
		vec3_t worldUp;
		qboolean zombieEffect = qfalse;

		if ( VectorCompare( backEnd.currentEntity->e.fireRiseDir, vec3_origin ) ) {
			VectorSet( backEnd.currentEntity->e.fireRiseDir, 0, 0, 1 );
		}

		if ( backEnd.currentEntity->e.hModel ) {    // world surfaces dont have an axis
			VectorRotate( backEnd.currentEntity->e.fireRiseDir, backEnd.currentEntity->e.axis, worldUp );
		} else {
			VectorCopy( backEnd.currentEntity->e.fireRiseDir, worldUp );
		}

		lowest = pStage->zFadeBounds[0];
		if ( lowest == -1000 ) {    // use entity alpha
			lowest = backEnd.currentEntity->e.shaderTime;
			zombieEffect = qtrue;
		}
		highest = pStage->zFadeBounds[1];
		if ( highest == -1000 ) {   // use entity alpha
			highest = backEnd.currentEntity->e.shaderTime;
			zombieEffect = qtrue;
		}
		range = highest - lowest;
		for ( i = 0; i < tess.numVertexes; i++ ) {
			dot = DotProduct( tess.normal[i], worldUp );

			// special handling for Zombie fade effect
			if ( zombieEffect ) {
				alpha = (float)backEnd.currentEntity->e.shaderRGBA[3] * ( dot + 1.0 ) / 2.0;
				alpha += ( 2.0 * (float)backEnd.currentEntity->e.shaderRGBA[3] ) * ( 1.0 - ( dot + 1.0 ) / 2.0 );
				if ( alpha > 255.0 ) {
					alpha = 255.0;
				} else if ( alpha < 0.0 ) {
					alpha = 0.0;
				}
				tess.svars.colors[i][3] = (byte)( alpha );
				continue;
			}

			if ( dot < highest ) {
				if ( dot > lowest ) {
					if ( dot < lowest + range / 2 ) {
						alpha = ( (float)pStage->constantColor[3] * ( ( dot - lowest ) / ( range / 2 ) ) );
					} else {
						alpha = ( (float)pStage->constantColor[3] * ( 1.0 - ( ( dot - lowest - range / 2 ) / ( range / 2 ) ) ) );
					}
					if ( alpha > 255.0 ) {
						alpha = 255.0;
					} else if ( alpha < 0.0 ) {
						alpha = 0.0;
					}

					// finally, scale according to the entity's alpha
					if ( backEnd.currentEntity->e.hModel ) {
						alpha *= (float)backEnd.currentEntity->e.shaderRGBA[3] / 255.0;
					}

					tess.svars.colors[i][3] = (byte)( alpha );
				} else {
					tess.svars.colors[i][3] = 0;
				}
			} else {
				tess.svars.colors[i][3] = 0;
			}
		}
	}
	break;
	case AGEN_VERTEX:
		if ( pStage->rgbGen != CGEN_VERTEX ) {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.colors[i][3] = tess.vertexColors[i][3];
			}
		}
		break;
	case AGEN_ONE_MINUS_VERTEX:
		for ( i = 0; i < tess.numVertexes; i++ )
		{
			tess.svars.colors[i][3] = 255 - tess.vertexColors[i][3];
		}
		break;
	case AGEN_PORTAL:
	{
		unsigned char alpha;

		for ( i = 0; i < tess.numVertexes; i++ )
		{
			float len;
			vec3_t v;

			VectorSubtract( tess.xyz[i], backEnd.viewParms.or.origin, v );
			len = VectorLength( v );

			len /= tess.shader->portalRange;

			if ( len < 0 ) {
				alpha = 0;
			} else if ( len > 1 )   {
				alpha = 0xff;
			} else
			{
				alpha = len * 0xff;
			}

			tess.svars.colors[i][3] = alpha;
		}
	}
	break;
	}

	//
	// fog adjustment for colors to fade out as fog increases
	//
	if ( tess.fogNum ) {
		switch ( pStage->adjustColorsForFog )
		{
		case ACFF_MODULATE_RGB:
			RB_CalcModulateColorsByFog( ( unsigned char * ) tess.svars.colors );
			break;
		case ACFF_MODULATE_ALPHA:
			RB_CalcModulateAlphasByFog( ( unsigned char * ) tess.svars.colors );
			break;
		case ACFF_MODULATE_RGBA:
			RB_CalcModulateRGBAsByFog( ( unsigned char * ) tess.svars.colors );
			break;
		case ACFF_NONE:
			break;
		}
	}

	// --- NOIR + RED pass (post-fog), independent controls ---
	{
		const qboolean gsInt    = r_greyscale->integer ? qtrue : qfalse;
		const float    gsValue  = r_greyscale->value;
		const qboolean gsActive = ( gsInt || (gsValue > 0.0f) ) ? qtrue : qfalse;
		const int      gothicMode = ( r_gothic ) ? r_gothic->integer : 0; // 0=off, 1=pure, 2=original

		if ( gothicMode || gsActive ) {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				byte r0 = tess.svars.colors[i][0];
				byte g0 = tess.svars.colors[i][1];
				byte b0 = tess.svars.colors[i][2];

				if ( gothicMode && IsRedDominant( r0, g0, b0 ) ) {
					// Red survives (pure/original)
					ApplyNoirRed( &tess.svars.colors[i][0], &tess.svars.colors[i][1], &tess.svars.colors[i][2],
					              r0, g0, b0, gothicMode );
				} else {
					// Non-red path: grayscale baseline
					int luma = LUMA( r0, g0, b0 );

					if ( gsActive ) {
						if ( gsInt ) {
							tess.svars.colors[i][0] = tess.svars.colors[i][1] = tess.svars.colors[i][2] = (byte)luma;
						} else {
							tess.svars.colors[i][0] = LERP( r0, luma, gsValue );
							tess.svars.colors[i][1] = LERP( g0, luma, gsValue );
							tess.svars.colors[i][2] = LERP( b0, luma, gsValue );
						}
					} else if ( gothicMode ) {
						// Gothic alone → full luma baseline
						tess.svars.colors[i][0] = tess.svars.colors[i][1] = tess.svars.colors[i][2] = (byte)luma;
					}
					// else: neither gothic nor greyscale → leave color as computed above
				}
			}
		}
	}

	//
	// software gamma correction
	//
	if ( R_UseSoftwareGamma() ) {
		for ( i = 0; i < tess.numVertexes; i++ ) {
			tess.svars.colors[i][0] = R_GammaByte( tess.svars.colors[i][0] );
			tess.svars.colors[i][1] = R_GammaByte( tess.svars.colors[i][1] );
			tess.svars.colors[i][2] = R_GammaByte( tess.svars.colors[i][2] );
		}
	}
}


/*
===============
ComputeTexCoords
===============
*/
static void ComputeTexCoords( shaderStage_t *pStage ) {
	int i;
	int b;

	for ( b = 0; b < NUM_TEXTURE_BUNDLES; b++ ) {
		int tm;

		//
		// generate the texture coordinates
		//
		switch ( pStage->bundle[b].tcGen )
		{
		case TCGEN_IDENTITY:
			memset( tess.svars.texcoords[b], 0, sizeof( float ) * 2 * tess.numVertexes );
			break;
		case TCGEN_TEXTURE:
			for ( i = 0 ; i < tess.numVertexes ; i++ ) {
				tess.svars.texcoords[b][i][0] = tess.texCoords[i][0][0];
				tess.svars.texcoords[b][i][1] = tess.texCoords[i][0][1];
			}
			break;
		case TCGEN_LIGHTMAP:
			for ( i = 0 ; i < tess.numVertexes ; i++ ) {
				tess.svars.texcoords[b][i][0] = tess.texCoords[i][1][0];
				tess.svars.texcoords[b][i][1] = tess.texCoords[i][1][1];
			}
			break;
		case TCGEN_VECTOR:
			for ( i = 0 ; i < tess.numVertexes ; i++ ) {
				tess.svars.texcoords[b][i][0] = DotProduct( tess.xyz[i], pStage->bundle[b].tcGenVectors[0] );
				tess.svars.texcoords[b][i][1] = DotProduct( tess.xyz[i], pStage->bundle[b].tcGenVectors[1] );
			}
			break;
		case TCGEN_FOG:
			RB_CalcFogTexCoords( ( float * ) tess.svars.texcoords[b] );
			break;
		case TCGEN_ENVIRONMENT_MAPPED:
			RB_CalcEnvironmentTexCoords( ( float * ) tess.svars.texcoords[b] );
			break;
		case TCGEN_FIRERISEENV_MAPPED:
			RB_CalcFireRiseEnvTexCoords( ( float * ) tess.svars.texcoords[b] );
			break;
		case TCGEN_BAD:
			return;
		}

		//
		// alter texture coordinates
		//
		for ( tm = 0; tm < pStage->bundle[b].numTexMods ; tm++ ) {
			switch ( pStage->bundle[b].texMods[tm].type )
			{
			case TMOD_NONE:
				tm = TR_MAX_TEXMODS;        // break out of for loop
				break;

			case TMOD_SWAP:
				RB_CalcSwapTexCoords( ( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_TURBULENT:
				RB_CalcTurbulentTexCoords( &pStage->bundle[b].texMods[tm].wave,
										   ( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_ENTITY_TRANSLATE:
				RB_CalcScrollTexCoords( backEnd.currentEntity->e.shaderTexCoord,
										( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_SCROLL:
				RB_CalcScrollTexCoords( pStage->bundle[b].texMods[tm].scroll,
										( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_SCALE:
				RB_CalcScaleTexCoords( pStage->bundle[b].texMods[tm].scale,
									   ( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_STRETCH:
				RB_CalcStretchTexCoords( &pStage->bundle[b].texMods[tm].wave,
										 ( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_TRANSFORM:
				RB_CalcTransformTexCoords( &pStage->bundle[b].texMods[tm],
										   ( float * ) tess.svars.texcoords[b] );
				break;

			case TMOD_ROTATE:
				RB_CalcRotateTexCoords( pStage->bundle[b].texMods[tm].rotateSpeed,
										( float * ) tess.svars.texcoords[b] );
				break;

			default:
				ri.Error( ERR_DROP, "ERROR: unknown texmod '%d' in shader '%s'", pStage->bundle[b].texMods[tm].type, tess.shader->name );
				break;
			}
		}
	}
}


/*
===============
RB_FlashlightComputeStageTexCoords

Fills tess.svars.texcoords[] for the given stage exactly as the base pass does
(tcGen + tcMods), so the additive dlight pass can modulate the light cookie
with the same texture coordinates that stage's image was drawn with.
No-op when stage is NULL.
===============
*/
void RB_FlashlightComputeStageTexCoords( shaderStage_t *stage ) {
	if ( stage ) {
		ComputeTexCoords( stage );
	}
}


/*
===============
RB_FlashlightSelectAlbedoStage

Returns the first stage in the current shader whose bundle[0] is a real
diffuse texture the additive dlight pass can modulate with: a non-NULL image
that is not the lightmap, not tr.whiteImage, and mapped with
tcGen == TCGEN_TEXTURE (rejecting environment / fire-rise / vector / fog /
lightmap / identity coordinate generation).  Returns NULL if there is none.
===============
*/
shaderStage_t *RB_FlashlightSelectAlbedoStage( void ) {
	int				i;
	shaderStage_t	*stage;
	textureBundle_t	*bundle;

	if ( !tess.xstages ) {
		return NULL;
	}

	for ( i = 0; i < tess.numPasses && i < MAX_SHADER_STAGES; i++ ) {
		stage = tess.xstages[i];
		if ( !stage ) {
			break;		// end of populated stages
		}
		bundle = &stage->bundle[0];
		if ( !bundle->image[0] ) {
			continue;
		}
		if ( bundle->isLightmap ) {
			continue;
		}
		if ( bundle->tcGen != TCGEN_TEXTURE ) {
			continue;
		}
		if ( bundle->image[0] == tr.whiteImage ) {
			continue;
		}
		return stage;
	}

	return NULL;
}


extern void R_Fog( glfog_t *curfog );

/*
==============
SetIteratorFog
	set the fog parameters for this pass
==============
*/
void SetIteratorFog( void ) {
	// changed for problem when you start the game with r_fastsky set to '1'
//	if(r_fastsky->integer || backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) {
	if ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) {
		R_FogOff();
		return;
	}

	if ( backEnd.refdef.rdflags & RDF_DRAWINGSKY ) {
		if ( glfogsettings[FOG_SKY].registered ) {
			R_Fog( &glfogsettings[FOG_SKY] );
		} else {
			R_FogOff();
		}

		return;
	}

	if ( skyboxportal && backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) {
		if ( glfogsettings[FOG_PORTALVIEW].registered ) {
			R_Fog( &glfogsettings[FOG_PORTALVIEW] );
		} else {
			R_FogOff();
		}
	} else {
		if ( glfogNum > FOG_NONE ) {
			R_Fog( &glfogsettings[FOG_CURRENT] );
		} else {
			R_FogOff();
		}
	}
}


/*
** RB_IterateStagesGeneric
*/
static void RB_IterateStagesGeneric( shaderCommands_t *input ) {
	int stage;

	for ( stage = 0; stage < MAX_SHADER_STAGES; stage++ )
	{
		shaderStage_t *pStage = tess.xstages[stage];

		if ( !pStage ) {
			break;
		}

		ComputeColors( pStage );
		ComputeTexCoords( pStage );

		if ( !setArraysOnce ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, input->svars.colors );
		}

		//
		// do multitexture
		//
		if ( pStage->bundle[1].image[0] != 0 ) {
			DrawMultitextured( input, stage );
		} else
		{
			int fadeStart, fadeEnd;

			if ( !setArraysOnce ) {
				qglTexCoordPointer( 2, GL_FLOAT, 0, input->svars.texcoords[0] );
			}

			//
			// set state
			//
			R_BindAnimatedImage( &pStage->bundle[0] );

			// Ridah, per stage fogging (detail textures)
			if ( tess.shader->noFog && pStage->isFogged ) {
				R_FogOn();
			} else if ( tess.shader->noFog && !pStage->isFogged ) {
				R_FogOff(); // turn it back off
			} else if ( backEnd.projection2D ) {
				R_FogOff();
			} else {    // make sure it's on
				R_FogOn();
			}
			// done.

			//----(SA)	fading model stuff
			fadeStart = backEnd.currentEntity->e.fadeStartTime;

			if ( fadeStart ) {
				fadeEnd = backEnd.currentEntity->e.fadeEndTime;
				if ( fadeStart > tr.refdef.time ) {       // has not started to fade yet
					GL_State( pStage->stateBits );
				} else
				{
					int i;
					unsigned int tempState;
					float alphaval;

					if ( fadeEnd < tr.refdef.time ) {     // entity faded out completely
						continue;
					}

					alphaval = (float)( fadeEnd - tr.refdef.time ) / (float)( fadeEnd - fadeStart );

					tempState = pStage->stateBits;
					// remove the current blend, and don't write to Z buffer
					tempState &= ~( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS | GLS_DEPTHMASK_TRUE );
					// set the blend to src_alpha, dst_one_minus_src_alpha
					tempState |= ( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
					GL_State( tempState );
					GL_Cull( CT_FRONT_SIDED );
					// modulate the alpha component of each vertex in the render list
					for ( i = 0; i < tess.numVertexes; i++ ) {
						tess.svars.colors[i][0] *= alphaval;
						tess.svars.colors[i][1] *= alphaval;
						tess.svars.colors[i][2] *= alphaval;
						tess.svars.colors[i][3] *= alphaval;
					}
				}
			} else {
				GL_State( pStage->stateBits );
			}
			//----(SA)	end

			//
			// draw
			//
			R_DrawElements( input->numIndexes, input->indexes );
		}
		// allow skipping out to show just lightmaps during development
		if ( r_lightmap->integer && ( pStage->bundle[0].isLightmap || pStage->bundle[1].isLightmap ) ) {
			break;
		}
	}
}


/*
** RB_StageIteratorGeneric
*/
void RB_StageIteratorGeneric( void ) {
	shaderCommands_t *input;
	shader_t		*shader;

	input = &tess;
	shader = input->shader;

	RB_DeformTessGeometry();

	//
	// log this call
	//
	if ( r_logFile->integer ) {
		// don't just call LogComment, or we will get
		// a call to va() every frame!
		GLimp_LogComment( va( "--- RB_StageIteratorGeneric( %s ) ---\n", tess.shader->name ) );
	}

	// set GL fog
	SetIteratorFog();

#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		// RF< so we can send the normals as an array
		qglEnableClientState( GL_NORMAL_ARRAY );
		qglEnable( GL_PN_TRIANGLES_ATI ); // ATI PN-Triangles extension
	}
#endif

	//
	// set face culling appropriately
	//
	GL_Cull( shader->cullType );

	// set polygon offset if necessary
	if ( shader->polygonOffset ) {
		qglEnable( GL_POLYGON_OFFSET_FILL );
		qglPolygonOffset( r_offsetFactor->value, r_offsetUnits->value );
	}

	//
	// if there is only a single pass then we can enable color
	// and texture arrays before we compile, otherwise we need
	// to avoid compiling those arrays since they will change
	// during multipass rendering
	//
	if ( tess.numPasses > 1 || shader->multitextureEnv ) {
		setArraysOnce = qfalse;
		qglDisableClientState( GL_COLOR_ARRAY );
		qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
	} else
	{
		setArraysOnce = qtrue;

		qglEnableClientState( GL_COLOR_ARRAY );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );

		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.texcoords[0] );
	}

	// RF, send normals only if required
	// This must be done first, since we can't change the arrays once they have been
	// locked
#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		qglNormalPointer( GL_FLOAT, 16, input->normal );
	}
#endif

	//
	// lock XYZ
	//
	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz ); // padded for SIMD
	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

	//
	// enable color and texcoord arrays after the lock if necessary
	//
	if ( !setArraysOnce ) {
		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		qglEnableClientState( GL_COLOR_ARRAY );
	}

	//
	// call shader function
	//
	RB_IterateStagesGeneric( input );

	//
	// now do any dynamic lighting needed
	//
	if ( tess.dlightBits && tess.shader->sort <= SS_OPAQUE
		 && !( tess.shader->surfaceFlags & ( SURF_NODLIGHT | SURF_SKY ) ) ) {
		ProjectDlightTexture();
	}

	//
	// now do fog
	//
	if ( tess.fogNum && tess.shader->fogPass ) {
		RB_FogPass();
	}

	//
	// unlock arrays
	//
	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}

	//
	// reset polygon offset
	//
	if ( shader->polygonOffset ) {
		qglDisable( GL_POLYGON_OFFSET_FILL );
	}

	// turn truform back off
#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		qglDisable( GL_PN_TRIANGLES_ATI );    // ATI PN-Triangles extension
		qglDisableClientState( GL_NORMAL_ARRAY );
	}
#endif
}


/*
** RB_StageIteratorVertexLitTexture
*/
void RB_StageIteratorVertexLitTexture( void ) {
	shaderCommands_t *input;
	shader_t        *shader;

	input = &tess;

	shader = input->shader;

	//
	// compute colors
	//
	RB_CalcDiffuseColor( ( unsigned char * ) tess.svars.colors );

	//
	// log this call
	//
	if ( r_logFile->integer ) {
		// don't just call LogComment, or we will get
		// a call to va() every frame!
		GLimp_LogComment( va( "--- RB_StageIteratorVertexLitTexturedUnfogged( %s ) ---\n", tess.shader->name ) );
	}


	// set GL fog
	SetIteratorFog();

	//
	// set face culling appropriately
	//
	GL_Cull( shader->cullType );

	//
	// set arrays and lock
	//
	qglEnableClientState( GL_COLOR_ARRAY );
	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );

#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		qglEnable( GL_PN_TRIANGLES_ATI ); // ATI PN-Triangles extension
		qglEnableClientState( GL_NORMAL_ARRAY );         // RF< so we can send the normals as an array
		qglNormalPointer( GL_FLOAT, 16, input->normal );
	}
#endif

	qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );
	qglTexCoordPointer( 2, GL_FLOAT, 16, tess.texCoords[0][0] );
	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz );


	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

	//
	// call special shade routine
	//
	R_BindAnimatedImage( &tess.xstages[0]->bundle[0] );
	GL_State( tess.xstages[0]->stateBits );
	R_DrawElements( input->numIndexes, input->indexes );

	//
	// now do any dynamic lighting needed
	//
	if ( tess.dlightBits && tess.shader->sort <= SS_OPAQUE ) {
		ProjectDlightTexture();
	}

	//
	// now do fog
	//
	if ( tess.fogNum && tess.shader->fogPass ) {
		RB_FogPass();
	}

	//
	// unlock arrays
	//
	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}

#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		qglDisable( GL_PN_TRIANGLES_ATI );    // ATI PN-Triangles extension
	}
#endif
}

//define	REPLACE_MODE

void RB_StageIteratorLightmappedMultitexture( void ) {
	shaderCommands_t *input;
	shader_t		*shader;

	input = &tess;
	shader = input->shader;

	//
	// log this call
	//
	if ( r_logFile->integer ) {
		// don't just call LogComment, or we will get
		// a call to va() every frame!
		GLimp_LogComment( va( "--- RB_StageIteratorLightmappedMultitexture( %s ) ---\n", tess.shader->name ) );
	}

	// set GL fog
	SetIteratorFog();

	//
	// set face culling appropriately
	//
	GL_Cull( shader->cullType );

	//
	// set color, pointers, and lock
	//
	GL_State( GLS_DEFAULT );
	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz );

#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		qglEnable( GL_PN_TRIANGLES_ATI ); // ATI PN-Triangles extension
		qglNormalPointer( GL_FLOAT, 16, input->normal );
	}
#endif

#ifdef REPLACE_MODE
	qglDisableClientState( GL_COLOR_ARRAY );
	qglColor3f( 1, 1, 1 );
	qglShadeModel( GL_FLAT );
#else
	qglEnableClientState( GL_COLOR_ARRAY );
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.constantColor255 );
#endif

	//
	// select base stage
	//
	GL_SelectTexture( 0 );

	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
	R_BindAnimatedImage( &tess.xstages[0]->bundle[0] );
	qglTexCoordPointer( 2, GL_FLOAT, 16, tess.texCoords[0][0] );

	//
	// configure second stage
	//
	GL_SelectTexture( 1 );
	qglEnable( GL_TEXTURE_2D );
	if ( r_lightmap->integer ) {
		GL_TexEnv( GL_REPLACE );
	} else {
		GL_TexEnv( GL_MODULATE );
	}

//----(SA)	modified for snooper
	if ( tess.xstages[0]->bundle[1].isLightmap && ( backEnd.refdef.rdflags & RDF_SNOOPERVIEW ) ) {
		GL_Bind( tr.whiteImage );
	} else {
		R_BindAnimatedImage( &tess.xstages[0]->bundle[1] );
	}

	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
	qglTexCoordPointer( 2, GL_FLOAT, 16, tess.texCoords[0][1] );

	//
	// lock arrays
	//
	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

	R_DrawElements( input->numIndexes, input->indexes );

	//
	// disable texturing on TEXTURE1, then select TEXTURE0
	//
	qglDisable( GL_TEXTURE_2D );
	qglDisableClientState( GL_TEXTURE_COORD_ARRAY );

	GL_SelectTexture( 0 );
#ifdef REPLACE_MODE
	GL_TexEnv( GL_MODULATE );
	qglShadeModel( GL_SMOOTH );
#endif

	//
	// now do any dynamic lighting needed
	//
	if ( tess.dlightBits && tess.shader->sort <= SS_OPAQUE ) {
		ProjectDlightTexture();
	}

	//
	// now do fog
	//
	if ( tess.fogNum && tess.shader->fogPass ) {
		RB_FogPass();
	}

	//
	// unlock arrays
	//
	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}

#ifndef USE_OPENGLES
	if ( qglPNTrianglesiATI && tess.ATI_tess ) {
		qglDisable( GL_PN_TRIANGLES_ATI );    // ATI PN-Triangles extension
	}
#endif
}

/*
** RB_EndSurface
*/
void RB_EndSurface( void ) {
	shaderCommands_t *input;

	input = &tess;

	if ( input->numIndexes == 0 ) {
		return;
	}

	if ( input->indexes[SHADER_MAX_INDEXES - 1] != 0 ) {
		ri.Error( ERR_DROP, "RB_EndSurface() - SHADER_MAX_INDEXES hit" );
	}
	if ( input->xyz[SHADER_MAX_VERTEXES - 1][0] != 0 ) {
		ri.Error( ERR_DROP, "RB_EndSurface() - SHADER_MAX_VERTEXES hit" );
	}

	if ( tess.shader == tr.shadowShader ) {
		RB_ShadowTessEnd();
		return;
	}

	// for debugging of sort order issues, stop rendering after a given sort value
	if ( r_debugSort->integer && r_debugSort->integer < tess.shader->sort ) {
		return;
	}

	if ( skyboxportal ) {
		// world
		if ( !( backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) ) {
			if ( tess.currentStageIteratorFunc == RB_StageIteratorSky ) {  // don't process these tris at all
				return;
			}
		}
		// portal sky
		else {
			if ( !drawskyboxportal ) {
				if ( !( tess.currentStageIteratorFunc == RB_StageIteratorSky ) ) {  // /only/ process sky tris
					return;
				}
			}
		}
	}

	//
	// update performance counters
	//
	backEnd.pc.c_shaders++;
	backEnd.pc.c_vertexes += tess.numVertexes;
	backEnd.pc.c_indexes += tess.numIndexes;
	backEnd.pc.c_totalIndexes += tess.numIndexes * tess.numPasses;

	//
	// call off to shader specific tess end function
	//
	tess.currentStageIteratorFunc();

	//
	// draw debugging stuff
	//
	if ( r_showtris->integer ) {
		DrawTris( input );
	}
	if ( r_shownormals->integer ) {
		DrawNormals( input );
	}


	// clear shader so we can tell we don't have any unclosed surfaces
	tess.numIndexes = 0;

	GLimp_LogComment( "----------\n" );
}

