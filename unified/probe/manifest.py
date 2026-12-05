import sys
from pathlib import Path
import xml.etree.ElementTree as E
F='http://schemas.microsoft.com/appx/manifest/foundation/windows10'
U='http://schemas.microsoft.com/appx/manifest/uap/windows10'
E.register_namespace('',F)
E.register_namespace('uap',U)
ns=lambda n:f'{{{F}}}{n}'
package=E.Element(ns('Package'), IgnorableNamespaces='uap')
E.SubElement(package,ns('Identity'),Name='WesKestis.MultiworldActivationProbe',Publisher='CN=Zelda Activation Probe',Version='1.0.0.0',ProcessorArchitecture='x64')
p=E.SubElement(package,ns('Properties'))
for k,v in [('DisplayName','Activation Probe'),('PublisherDisplayName','Development'),('Logo','Store.png')]:
 E.SubElement(p,ns(k)).text=v
d=E.SubElement(package,ns('Dependencies'))
E.SubElement(d,ns('TargetDeviceFamily'),Name='Windows.Universal',MinVersion='10.0.19041.0',MaxVersionTested='10.0.26100.0')
E.SubElement(d,ns('PackageDependency'),Name='Microsoft.VCLibs.140.00',Publisher='CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US',MinVersion='14.0.33519.0')
E.SubElement(E.SubElement(package,ns('Resources')),ns('Resource'),Language='en-US')
apps=E.SubElement(package,ns('Applications'))
for i in range(5):
 desc={'Id':'Hub','StartPage':'probe/index.html'} if i==0 else {'Id':f'Probe{i}','Executable':fr'Native\probe{i}\probe{i}.exe','EntryPoint':'Native.App'}
 if i==4:desc={'Id':'Ui','StartPage':'hub/index.html'}
 app=E.SubElement(apps,ns('Application'),desc)
 visual={'DisplayName':'Activation Probe','Description':'Activation Probe','BackgroundColor':'#111111','Square150x150Logo':'Square150.png','Square44x44Logo':'Square44.png'}
 if i:visual['AppListEntry']='none'
 E.SubElement(app,f'{{{U}}}VisualElements',visual)
 if i in (1,2,3):
  ext=E.SubElement(E.SubElement(app,ns('Extensions')),f'{{{U}}}Extension',Category='windows.protocol')
  E.SubElement(ext,f'{{{U}}}Protocol',Name=f'wk-native-probe-{i}')
  if i==1:
   fusion=E.SubElement(app.find(ns('Extensions')),f'{{{U}}}Extension',Category='windows.protocol')
   E.SubElement(fusion,f'{{{U}}}Protocol',Name='wk-zelda-fusion')
capabilities=E.SubElement(package,ns('Capabilities'))
for name in ('internetClient','privateNetworkClientServer'):
 E.SubElement(capabilities,ns('Capability'),Name=name)
Path(sys.argv[1]).write_bytes(E.tostring(package,encoding='utf-8',xml_declaration=True))
