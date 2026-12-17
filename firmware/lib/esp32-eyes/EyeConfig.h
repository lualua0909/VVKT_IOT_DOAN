/***************************************************
Copyright (c) 2020 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version. 

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses 
****************************************************/

#ifndef _EYECONFIG_h
#define _EYECONFIG_h

#include <Arduino.h>
struct EyeConfig
{
	int16_t OffsetX = 0;
	int16_t OffsetY = 0;

 	int16_t Height = 0;
	int16_t Width = 0;

	float Slope_Top = 0;
	float Slope_Bottom = 0;

	int16_t Radius_Top = 0;
	int16_t Radius_Bottom = 0;

	int16_t Inverse_Radius_Top = 0;
	int16_t Inverse_Radius_Bottom = 0;

	int16_t Inverse_Offset_Top = 0;
	int16_t Inverse_Offset_Bottom = 0;
};

#endif