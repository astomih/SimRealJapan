"""UE 5.5 Python commandlet. Build the vehicle plume and patch only the foam layer of Tokyo water."""
import unreal as u

lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
prop = u.MaterialProperty

# Smooth value noise. No texture dependency for the moving wisps or fine sea foam.
noise = """
struct FSurfaceNoise {
    float hash(float2 p) {
        float3 q = frac(p.xyx * float3(.1031,.1030,.0973));
        q += dot(q,q.yzx + 33.33);
        return frac((q.x+q.y)*q.z);
    }
    float n(float2 p) {
        float2 i = floor(p), f = frac(p);
        f = f*f*(3.-2.*f);
        return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),
            lerp(hash(i+float2(0,1)),hash(i+1),f.x), f.y);
    }
};
FSurfaceNoise s;
"""
plume_code = noise + """
float2 q = float2(frac(Coord.x),Coord.y)*2.-1.;
if (Coord.x > 3.5) return saturate(1.-dot(q,q)); // sparks
if (Coord.x > 1.5) return smoothstep(1.,.5,abs(q.x)); // rubber or ribbon
float2 v = q*2.1 + float2(T*.41,T*.62);
float f = s.n(v)*.54 + s.n(v*2.14+7.)*.28 + s.n(v*5.5)*.18;
return saturate(.98 - dot(q,q) + .74*(f-.53)) * smoothstep(.09,.77,f);
"""
wake_code = noise + """
if (Region.z <= 0) return 0;
float2 uv = (P.xy - Region.xy)*Region.z + .5;
float edge = min(min(uv.x,uv.y), min(1.-uv.x,1.-uv.y));
[branch] if (edge <= 0) return 0;
float2 m = P.xy*.01;
float2 drift = float2(s.n(m*.41+T*.23),s.n(m*.32-T*.18))-.5;
float mask = Texture2DSampleLevel(WakeTex,WakeTexSampler,uv+drift*.0028,0).r;
[branch] if (mask < .002) return 0;
float2 p = m * 1.36 + 1.3*drift;
float f = s.n(p+T*.39)*.44 + s.n(p*2.37-T*.31)*.31 + s.n(p*7.53+T*.51)*.25;
float foam = smoothstep(.48,.84,f + mask*.42);
return saturate(mask*(.31+1.32*foam))*smoothstep(0.,.035,edge);
"""

def node(cls,x,y,**fields):
    e=edit.create_material_expression(mat,cls,x,y)
    for k,v in fields.items():
        e.set_editor_property(k,v)
    return e

def wire(a,b,pin='',out=''):
    assert edit.connect_material_expressions(a,out,b,pin),(a,out,b,pin)

def custom(code,x,y,inputs):
    pins=[]
    for name in inputs:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    return node(u.MaterialExpressionCustom,x,y,code=code,inputs=pins,
                output_type=u.CustomMaterialOutputType.CMOT_FLOAT1,description='Ride FX')

def save():
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    u.log('FX saved '+mat.get_name())

folder='/Game/Vehicles/FX'
path=folder+'/M_RidePlume'
mat=u.load_asset(path) if lib.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(
    'M_RidePlume',folder,u.Material,u.MaterialFactoryNew())
edit.delete_all_material_expressions(mat)
mat.set_editor_property('two_sided',True)
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
alpha=custom(plume_code,-700,480,['Coord','T'])
wire(node(u.MaterialExpressionTextureCoordinate,-1020,410),alpha,'Coord')
wire(node(u.MaterialExpressionTime,-1020,660),alpha,'T')
vc=node(u.MaterialExpressionVertexColor,-740,100)
product=node(u.MaterialExpressionMultiply,-420,430)
wire(vc,product,'A','A')
wire(alpha,product,'B')
power=node(u.MaterialExpressionMultiply,-380,130)
wire(vc,power,'A')
wire(node(u.MaterialExpressionScalarParameter,-740,-100,parameter_name='Brightness',default_value=1.8),power,'B')
assert edit.connect_material_property(power,'',prop.MP_EMISSIVE_COLOR)
assert edit.connect_material_property(product,'',prop.MP_OPACITY)
save()

mat=u.load_asset('/Game/Water/Tokyo/M_CustomWater_Tokyo')
pin=prop.MP_EMISSIVE_COLOR
old=edit.get_material_property_input_node(mat,pin)
old_pin=edit.get_material_property_input_node_output_name(mat,pin)
if str(old.get_editor_property('desc'))=='RideWake':
    sources=edit.get_inputs_for_material_expression(mat,old)
    wake=next(e for e in sources if isinstance(e,u.MaterialExpressionCustom))
    wake.set_editor_property('code',wake_code)
else:
    wake=custom(wake_code,-1110,2910,['P','Region','WakeTex','T'])
    wire(node(u.MaterialExpressionWorldPosition,-1580,2600),wake,'P')
    wire(node(u.MaterialExpressionVectorParameter,-1580,2790,parameter_name='WakeRegion',
              default_value=u.LinearColor(0,0,0,0)),wake,'Region')
    wire(node(u.MaterialExpressionTextureObjectParameter,-1580,3030,parameter_name='HullWake',
              texture=u.load_asset('/Engine/EngineResources/Black')),wake,'WakeTex')
    wire(node(u.MaterialExpressionTime,-1580,3370),wake,'T')
    for pin,color in [(prop.MP_BASE_COLOR,(.66,.86,.88)),(prop.MP_EMISSIVE_COLOR,(.52,.79,.87))]:
        old=edit.get_material_property_input_node(mat,pin)
        old_pin=edit.get_material_property_input_node_output_name(mat,pin)
        y=2480 if pin==prop.MP_BASE_COLOR else 3040
        layer=node(u.MaterialExpressionLinearInterpolate,-430,y,desc='RideWake')
        wire(old,layer,'A',old_pin)
        wire(node(u.MaterialExpressionConstant3Vector,-820,y,constant=u.LinearColor(*color,1.)),layer,'B')
        wire(wake,layer,'Alpha')
        assert edit.connect_material_property(layer,'',pin)
save()
