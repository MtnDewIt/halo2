#include "shell/halo_guid.h"

bool i343::HaloMapId::IsBuiltInMapAndInsertionPointPair() const
{
	return data3 == 0x8888 && tail() == 0;
}

bool i343::HaloMapId::IsNotNull() const
{
	return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
}
