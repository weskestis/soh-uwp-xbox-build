using System;
using System.Runtime.InteropServices;
[ComImport,Guid("2e941141-7f97-4756-ba1d-9decde894a3d"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAppActivate {
    [PreserveSig] int ActivateApplication([MarshalAs(UnmanagedType.LPWStr)]string id,
        [MarshalAs(UnmanagedType.LPWStr)]string args, uint flags, out uint pid);
}
public static class StartProbe {
    [DllImport("ole32.dll")] static extern int CoAllowSetForegroundWindow([MarshalAs(UnmanagedType.IUnknown)] object unk, IntPtr reserved);
    public static uint Run(string id) {
        object obj=Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("45BA127D-10A8-46EA-8AB7-56EA9078943C")));
        CoAllowSetForegroundWindow(obj, IntPtr.Zero);
        uint pid; int hr=((IAppActivate)obj).ActivateApplication(id, "", 0, out pid);
        Marshal.ThrowExceptionForHR(hr); return pid;
    }
}
