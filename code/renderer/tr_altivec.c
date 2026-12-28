/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

/* This file is only compiled for PowerPC builds with Altivec support.
   Altivec intrinsics need to be in a separate file, so GCC's -maltivec
   command line can enable them, but give us the option to _not_ use that
   on other files, where the compiler might then generate Altivec
   instructions for normal floating point, crashing on G3 (etc) processors. */

#include "tr_local.h" 

#if idppc_altivec

#if !defined(__APPLE__)
#include <altivec.h>
#endif

void ProjectDlightTexture_altivec( void ) {
	int		i, l;
	vec_t	origin0, origin1, origin2;
	float   texCoords0, texCoords1;
	vector float floatColorVec0, floatColorVec1;
	vector float modulateVec, colorVec, zero;
	vector short colorShort;
	vector signed int colorInt;
	vector unsigned char floatColorVecPerm, modulatePerm, colorChar;
	vector unsigned char vSel = VECCONST_UINT8(0x00, 0x00, 0x00, 0xff,
                                               0x00, 0x00, 0x00, 0xff,
                                               0x00, 0x00, 0x00, 0xff,
                                               0x00, 0x00, 0x00, 0xff);
	float	*texCoords;
	byte	*colors;
	byte	clipBits[SHADER_MAX_VERTEXES];
	float	texCoordsArray[SHADER_MAX_VERTEXES][2];
	byte	colorArray[SHADER_MAX_VERTEXES][4];
	glIndex_t	hitIndexes[SHADER_MAX_INDEXES];
	int		numIndexes;
	float	scale;
	float	radius;
	vec3_t	floatColor; // RGB in 0..255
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

	// There has to be a better way to do this so that floatColor
	// and/or modulate are already 16-byte aligned.
	floatColorVecPerm = vec_lvsl(0,(float *)floatColor);
	modulatePerm = vec_lvsl(0,(float *)&modulate);
	modulatePerm = (vector unsigned char)vec_splat((vector unsigned int)modulatePerm,0);
	zero = (vector float)vec_splat_s8(0);

	for ( l = 0 ; l < backEnd.refdef.num_dlights ; l++ ) {
		dlight_t	*dl;

		if ( !( tess.dlightBits & ( 1u << l ) ) ) {
			continue;	// this surface definitely doesn't have any of this light
		}
		texCoords = texCoordsArray[0];
		falloffCoords = falloffCoordsArray[0];
		spotCoords = spotCoordsArray[0];
		colors = colorArray[0];
		spotPerPixel = qfalse;

		dl = &backEnd.refdef.dlights[l];
		origin0 = dl->transformed[0];
		origin1 = dl->transformed[1];
		origin2 = dl->transformed[2];
		radius = dl->radiusLocal; // flashlight local-space radius
		scale = 1.0f / radius;

		// --- GOTHIC & GREYSCALE (independent) ---
		{
			const int      gothicMode = ( r_gothic ) ? r_gothic->integer : 0; // 0=off, 1=pure red, 2=original red
			const qboolean gsInt      = r_greyscale->integer ? qtrue : qfalse;
			const float    gsValue    = r_greyscale->value;
			const qboolean gsActive   = ( gsInt || (gsValue > 0.0f) ) ? qtrue : qfalse;

			// Source color as bytes (0..255) for dominance test and luma
			byte srcR = (byte)Com_Clamp( 0, 255, dl->color[0] * 255.0f );
			byte srcG = (byte)Com_Clamp( 0, 255, dl->color[1] * 255.0f );
			byte srcB = (byte)Com_Clamp( 0, 255, dl->color[2] * 255.0f );

			if ( gothicMode ) {
				// Red override if the *original* light is red-dominant
				if ( IsRedDominant( srcR, srcG, srcB ) ) {
					if ( gothicMode == 2 ) {
						// original red intensity
						floatColor[0] = (float)srcR;
					} else {
						// pure red
						floatColor[0] = 255.0f;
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

		floatColorVec0 = vec_ld(0, floatColor);
		floatColorVec1 = vec_ld(11, floatColor);
		floatColorVec0 = vec_perm(floatColorVec0,floatColorVec0,floatColorVecPerm);

		// flashlight
		if ( dl->spot ) {
			vec3_t	origin, axis, upRef, right, upVec, toVertex, dist, toView;
			vec3_t	viewOriginLocal, viewFwdLocal;
			float	cosInner, cosOuter;
			qboolean	usePerPixel;

			VectorCopy( dl->transformed, origin );
			cosInner = dl->cosInner;
			cosOuter = dl->cosOuter;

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
							clip = 1;
						} else if ( z > radius ) {
							clip = 2;
						}

						// view depth of this vertex: the denominator GL uses for
						// perspective-correct interpolation of the lookup coordinates
						VectorSubtract( tess.xyz[i], viewOriginLocal, toView );
						w = DotProduct( toView, viewFwdLocal );

						// unit 1: 4-component homogeneous angular cone projection.
						// Same formula as ProjectDlightTexture_scalar: s, t and q are
						// affine in the vertex position, so GL's perspective-correct
						// interpolation is exact and the hardware divide (s/q, t/q)
						// gives the exact per-pixel cone lookup for the frustum
						// R(w) = startRadiusLocal + w * tanOuter.
						q = startRadiusLocal + w * tanOuter;
						if ( fabs( q ) < 1e-6f ) {
							q = 1e-6f;
						}
						spotCoords[0] = 0.5f * q + 0.5f * DotProduct( toVertex, right );
						spotCoords[1] = 0.5f * q + 0.5f * DotProduct( toVertex, upVec );
						spotCoords[2] = 0.0f;
						spotCoords[3] = q;

						// unit 2: same 2D distance falloff profile as the scalar path.
						// u (falloffCoords[0]) stays the axial gate (z <= 0 -> dead
						// zone, z >= radius -> clamped to 1).  v (falloffCoords[1]) is
						// the range-window coordinate: euclidean length boosted
						// off-axis, blended with axial z by beta, not clamped here.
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

						clipBits[i] = clip;

						modulate = 1.0f;
						modulateVec = vec_ld(0,(float *)&modulate);
						modulateVec = vec_perm(modulateVec,modulateVec,modulatePerm);
						colorVec = vec_madd(floatColorVec0,modulateVec,zero);
						colorInt = vec_cts(colorVec,0);	// RGBx
						colorShort = vec_pack(colorInt,colorInt);		// RGBxRGBx
						colorChar = vec_packsu(colorShort,colorShort);	// RGBxRGBxRGBxRGBx
						colorChar = vec_sel(colorChar,vSel,vSel);		// RGBARGBARGBARGBA replace alpha with 255
						vec_ste((vector unsigned int)colorChar,0,(unsigned int *)colors);	// store color
					}
				} else {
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
								modulate *= spot;
							}
						}
						clipBits[i] = clip;

						modulateVec = vec_ld(0,(float *)&modulate);
						modulateVec = vec_perm(modulateVec,modulateVec,modulatePerm);
						colorVec = vec_madd(floatColorVec0,modulateVec,zero);
						colorInt = vec_cts(colorVec,0);	// RGBx
						colorShort = vec_pack(colorInt,colorInt);		// RGBxRGBx
						colorChar = vec_packsu(colorShort,colorShort);	// RGBxRGBxRGBxRGBx
						colorChar = vec_sel(colorChar,vSel,vSel);		// RGBARGBARGBARGBA replace alpha with 255
						vec_ste((vector unsigned int)colorChar,0,(unsigned int *)colors);	// store color
					}
				}
			}
		} else {
			for ( i = 0 ; i < tess.numVertexes ; i++, texCoords += 2, colors += 4 ) {
				int		clip = 0;
				vec_t dist0, dist1, dist2;
				
				dist0 = origin0 - tess.xyz[i][0];
				dist1 = origin1 - tess.xyz[i][1];
				dist2 = origin2 - tess.xyz[i][2];

				backEnd.pc.c_dlightVertexes++;

				texCoords0 = 0.5f + dist0 * scale;
				texCoords1 = 0.5f + dist1 * scale;

				if( !r_dlightBacks->integer &&
						// dist . tess.normal[i]
						( dist0 * tess.normal[i][0] +
						dist1 * tess.normal[i][1] +
						dist2 * tess.normal[i][2] ) < 0.0f ) {
					clip = 63;
				} else {
					if ( texCoords0 < 0.0f ) {
						clip |= 1;
					} else if ( texCoords0 > 1.0f ) {
						clip |= 2;
					}
					if ( texCoords1 < 0.0f ) {
						clip |= 4;
					} else if ( texCoords1 > 1.0f ) {
						clip |= 8;
					}
					texCoords[0] = texCoords0;
					texCoords[1] = texCoords1;

					// modulate the strength based on the height and color
					if ( dist2 > radius ) {
						clip |= 16;
						modulate = 0.0f;
					} else if ( dist2 < -radius ) {
						clip |= 32;
						modulate = 0.0f;
					} else {
						dist2 = Q_fabs(dist2);
						if ( dist2 < radius * 0.5f ) {
							modulate = 1.0f;
						} else {
							modulate = 2.0f * (radius - dist2) * scale;
						}
					}
				}
				clipBits[i] = clip;

				modulateVec = vec_ld(0,(float *)&modulate);
				modulateVec = vec_perm(modulateVec,modulateVec,modulatePerm);
				colorVec = vec_madd(floatColorVec0,modulateVec,zero);
				colorInt = vec_cts(colorVec,0);	// RGBx
				colorShort = vec_pack(colorInt,colorInt);		// RGBxRGBx
				colorChar = vec_packsu(colorShort,colorShort);	// RGBxRGBxRGBxRGBx
				colorChar = vec_sel(colorChar,vSel,vSel);		// RGBARGBARGBARGBA replace alpha with 255
				vec_ste((vector unsigned int)colorChar,0,(unsigned int *)colors);	// store color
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

			} else
			{
				// flashlight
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

					// Ridah, overdraw lights several times, rather than sending
					//	multiple lights through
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


void RB_CalcDiffuseColor_altivec( unsigned char *colors )
{
	int				i;
	float			*v, *normal;
	trRefEntity_t	*ent;
	vec3_t			lightDir;
	int				numVertexes;
	vector unsigned char vSel = VECCONST_UINT8(0x00, 0x00, 0x00, 0xff,
                                               0x00, 0x00, 0x00, 0xff,
                                               0x00, 0x00, 0x00, 0xff,
                                               0x00, 0x00, 0x00, 0xff);
	vector float ambientLightVec;
	vector float directedLightVec;
	vector float lightDirVec;
	vector float normalVec0, normalVec1;
	vector float incomingVec0, incomingVec1, incomingVec2;
	vector float zero, jVec;
	vector signed int jVecInt;
	vector signed short jVecShort;
	vector unsigned char jVecChar, normalPerm;
	ent = backEnd.currentEntity;
	// A lot of this could be simplified if we made sure
	// entities light info was 16-byte aligned.
	jVecChar = vec_lvsl(0, ent->ambientLight);
	ambientLightVec = vec_ld(0, (vector float *)ent->ambientLight);
	jVec = vec_ld(11, (vector float *)ent->ambientLight);
	ambientLightVec = vec_perm(ambientLightVec,jVec,jVecChar);

	jVecChar = vec_lvsl(0, ent->directedLight);
	directedLightVec = vec_ld(0,(vector float *)ent->directedLight);
	jVec = vec_ld(11,(vector float *)ent->directedLight);
	directedLightVec = vec_perm(directedLightVec,jVec,jVecChar);	 

	jVecChar = vec_lvsl(0, ent->lightDir);
	lightDirVec = vec_ld(0,(vector float *)ent->lightDir);
	jVec = vec_ld(11,(vector float *)ent->lightDir);
	lightDirVec = vec_perm(lightDirVec,jVec,jVecChar);	 
 
	zero = (vector float)vec_splat_s8(0);
	VectorCopy( ent->lightDir, lightDir );

	v = tess.xyz[0];
	normal = tess.normal[0];

	normalPerm = vec_lvsl(0,normal);
	numVertexes = tess.numVertexes;
	for (i = 0 ; i < numVertexes ; i++, v += 4, normal += 4) {
		normalVec0 = vec_ld(0,(vector float *)normal);
		normalVec1 = vec_ld(11,(vector float *)normal);
		normalVec0 = vec_perm(normalVec0,normalVec1,normalPerm);
		incomingVec0 = vec_madd(normalVec0, lightDirVec, zero);
		incomingVec1 = vec_sld(incomingVec0,incomingVec0,4);
		incomingVec2 = vec_add(incomingVec0,incomingVec1);
		incomingVec1 = vec_sld(incomingVec1,incomingVec1,4);
		incomingVec2 = vec_add(incomingVec2,incomingVec1);
		incomingVec0 = vec_splat(incomingVec2,0);
		incomingVec0 = vec_max(incomingVec0,zero);
		normalPerm = vec_lvsl(12,normal);
		jVec = vec_madd(incomingVec0, directedLightVec, ambientLightVec);
		jVecInt = vec_cts(jVec,0);	// RGBx
		jVecShort = vec_pack(jVecInt,jVecInt);		// RGBxRGBx
		jVecChar = vec_packsu(jVecShort,jVecShort);	// RGBxRGBxRGBxRGBx
		jVecChar = vec_sel(jVecChar,vSel,vSel);		// RGBARGBARGBARGBA replace alpha with 255
		vec_ste((vector unsigned int)jVecChar,0,(unsigned int *)&colors[i*4]);	// store color
	}
}

void LerpMeshVertexes_altivec(md3Surface_t *surf, float backlerp)
{
	short	*oldXyz, *newXyz, *oldNormals, *newNormals;
	float	*outXyz, *outNormal;
	float	oldXyzScale QALIGN(16);
	float   newXyzScale QALIGN(16);
	float	oldNormalScale QALIGN(16);
	float newNormalScale QALIGN(16);
	int		vertNum;
	unsigned lat, lng;
	int		numVerts;

	outXyz = tess.xyz[tess.numVertexes];
	outNormal = tess.normal[tess.numVertexes];

	newXyz = (short *)((byte *)surf + surf->ofsXyzNormals)
		+ (backEnd.currentEntity->e.frame * surf->numVerts * 4);
	newNormals = newXyz + 3;

	newXyzScale = MD3_XYZ_SCALE * (1.0 - backlerp);
	newNormalScale = 1.0 - backlerp;

	numVerts = surf->numVerts;

	if ( backlerp == 0 ) {
		vector signed short newNormalsVec0;
		vector signed short newNormalsVec1;
		vector signed int newNormalsIntVec;
		vector float newNormalsFloatVec;
		vector float newXyzScaleVec;
		vector unsigned char newNormalsLoadPermute;
		vector unsigned char newNormalsStorePermute;
		vector float zero;
		
		newNormalsStorePermute = vec_lvsl(0,(float *)&newXyzScaleVec);
		newXyzScaleVec = *(vector float *)&newXyzScale;
		newXyzScaleVec = vec_perm(newXyzScaleVec,newXyzScaleVec,newNormalsStorePermute);
		newXyzScaleVec = vec_splat(newXyzScaleVec,0);		
		newNormalsLoadPermute = vec_lvsl(0,newXyz);
		newNormalsStorePermute = vec_lvsr(0,outXyz);
		zero = (vector float)vec_splat_s8(0);
		//
		// just copy the vertexes
		//
		for (vertNum=0 ; vertNum < numVerts ; vertNum++,
			newXyz += 4, newNormals += 4,
			outXyz += 4, outNormal += 4) 
		{
			newNormalsLoadPermute = vec_lvsl(0,newXyz);
			newNormalsStorePermute = vec_lvsr(0,outXyz);
			newNormalsVec0 = vec_ld(0,newXyz);
			newNormalsVec1 = vec_ld(16,newXyz);
			newNormalsVec0 = vec_perm(newNormalsVec0,newNormalsVec1,newNormalsLoadPermute);
			newNormalsIntVec = vec_unpackh(newNormalsVec0);
			newNormalsFloatVec = vec_ctf(newNormalsIntVec,0);
			newNormalsFloatVec = vec_madd(newNormalsFloatVec,newXyzScaleVec,zero);
			newNormalsFloatVec = vec_perm(newNormalsFloatVec,newNormalsFloatVec,newNormalsStorePermute);
			//outXyz[0] = newXyz[0] * newXyzScale;
			//outXyz[1] = newXyz[1] * newXyzScale;
			//outXyz[2] = newXyz[2] * newXyzScale;

			lat = ( newNormals[0] >> 8 ) & 0xff;
			lng = ( newNormals[0] & 0xff );
			lat *= (FUNCTABLE_SIZE/256);
			lng *= (FUNCTABLE_SIZE/256);

			// decode X as cos( lat ) * sin( long )
			// decode Y as sin( lat ) * sin( long )
			// decode Z as cos( long )

			outNormal[0] = tr.sinTable[(lat+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK] * tr.sinTable[lng];
			outNormal[1] = tr.sinTable[lat] * tr.sinTable[lng];
			outNormal[2] = tr.sinTable[(lng+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK];

			vec_ste(newNormalsFloatVec,0,outXyz);
			vec_ste(newNormalsFloatVec,4,outXyz);
			vec_ste(newNormalsFloatVec,8,outXyz);
		}
	} else {
		//
		// interpolate and copy the vertex and normal
		//
		oldXyz = (short *)((byte *)surf + surf->ofsXyzNormals)
			+ (backEnd.currentEntity->e.oldframe * surf->numVerts * 4);
		oldNormals = oldXyz + 3;

		oldXyzScale = MD3_XYZ_SCALE * backlerp;
		oldNormalScale = backlerp;

		for (vertNum=0 ; vertNum < numVerts ; vertNum++,
			oldXyz += 4, newXyz += 4, oldNormals += 4, newNormals += 4,
			outXyz += 4, outNormal += 4) 
		{
			vec3_t uncompressedOldNormal, uncompressedNewNormal;

			// interpolate the xyz
			outXyz[0] = oldXyz[0] * oldXyzScale + newXyz[0] * newXyzScale;
			outXyz[1] = oldXyz[1] * oldXyzScale + newXyz[1] * newXyzScale;
			outXyz[2] = oldXyz[2] * oldXyzScale + newXyz[2] * newXyzScale;

			// FIXME: interpolate lat/long instead?
			lat = ( newNormals[0] >> 8 ) & 0xff;
			lng = ( newNormals[0] & 0xff );
			lat *= 4;
			lng *= 4;
			uncompressedNewNormal[0] = tr.sinTable[(lat+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK] * tr.sinTable[lng];
			uncompressedNewNormal[1] = tr.sinTable[lat] * tr.sinTable[lng];
			uncompressedNewNormal[2] = tr.sinTable[(lng+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK];

			lat = ( oldNormals[0] >> 8 ) & 0xff;
			lng = ( oldNormals[0] & 0xff );
			lat *= 4;
			lng *= 4;

			uncompressedOldNormal[0] = tr.sinTable[(lat+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK] * tr.sinTable[lng];
			uncompressedOldNormal[1] = tr.sinTable[lat] * tr.sinTable[lng];
			uncompressedOldNormal[2] = tr.sinTable[(lng+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK];

			outNormal[0] = uncompressedOldNormal[0] * oldNormalScale + uncompressedNewNormal[0] * newNormalScale;
			outNormal[1] = uncompressedOldNormal[1] * oldNormalScale + uncompressedNewNormal[1] * newNormalScale;
			outNormal[2] = uncompressedOldNormal[2] * oldNormalScale + uncompressedNewNormal[2] * newNormalScale;

//			VectorNormalize (outNormal);
		}
    	VectorArrayNormalize((vec4_t *)tess.normal[tess.numVertexes], numVerts);
   	}
}

#endif
