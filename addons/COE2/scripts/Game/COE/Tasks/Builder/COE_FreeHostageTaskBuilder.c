//------------------------------------------------------------------------------------------------
[SCR_BaseContainerLocalizedTitleField(propertyName: "m_sTaskName")]
class COE_FreeHostageTaskBuilder : COE_BaseTaskBuilder
{
	//------------------------------------------------------------------------------------------------
	override KSC_BaseTask Build(COE_AO ao)
	{
		COE_GameMode gameMode = COE_GameMode.GetInstance();
		if (!gameMode)
			return null;
		
		COE_FactionManager factionManager = COE_FactionManager.Cast(GetGame().GetFactionManager());
		if (!factionManager)
			return null;
		
		array<ResourceName> entries = {};
		
		IEntity structure; vector pos;
		Tuple2<IEntity, array<ref PointInfo>> slot = ao.GetRandomBuildingWithSlots(EEditableEntityLabel.ROLE_SCOUT);
		if (slot)
		{
			structure = slot.param1;
			PointInfo point = slot.param2.GetRandomElement();
			point.Init(structure);
			vector transform[4];
			point.GetWorldTransform(transform);
			pos = transform[3];
		}
		else
		{
			structure = ao.SpawnCampTentInFlatSlot();
			if (structure)
			{
				pos = structure.GetOrigin();
			}
			else if (!ao.GetRandomCampFallbackPos(pos))
			{
				return null;
			}

			ao.AddPositionToDefend(pos);
		}
		
		entries.Clear();
		factionManager.GetFactionEntityListWithLabel(factionManager.GetPlayerFaction(), EEntityCatalogType.CHARACTER, EEditableEntityLabel.TRAIT_UNARMED, entries);
		if (entries.IsEmpty())
			return null;
		
		float y = pos[1];
		KSC_CircleArea area = KSC_CircleArea(pos, 5);
		pos = area.SamplePointInArea();
		pos[1] = y;
		SCR_WorldTools.FindEmptyTerrainPosition(pos, pos, 5);
		SCR_ChimeraCharacter hostage = KSC_GameTools.SpawnCharacterPrefab(entries.GetRandomElement(), pos, Math.RandomFloat(0, 360));
		ao.AddEntity(hostage);
		SCR_CharacterControllerComponent hostageCharController = SCR_CharacterControllerComponent.Cast(hostage.GetCharacterController());
		hostageCharController.ACE_Captives_SetCaptive(true);
		
		KSC_FreeHostageTask task = KSC_FreeHostageTask.Cast(SpawnTaskEntity(hostage.GetOrigin()));
		if (!task)
			return null;
		
		task.SetParams(factionManager.GetPlayerFaction(), hostage);
		return task;
	}
}
