// Optional Electromux Android extension. Standard Electron ignores these hints.
import 'electron';

declare global {
  namespace Electron {
    interface App {
      startAndroidSession?(options: { title: string; keepCpuAwake?: boolean },
        interrupted: (reason: 'stop' | 'service-ended') => void): Promise<string>;
      setAndroidSessionCpuAwake?(sessionId: string, awake: boolean): boolean;
      stopAndroidSession?(sessionId: string): boolean;
      startAndroidOngoingWork?(options: { title: string; body?: string; timeoutMs: number },
        interrupted: (reason: 'stop' | 'timeout') => void): string;
      finishAndroidOngoingWork?(jobId: string): boolean;
      checkAndroidStorageAccess?(path: string): Promise<{
        kind: 'file' | 'directory' | 'other' | 'missing' | 'unavailable' | 'document' | 'unknown-document';
        readable: boolean;
        writable: boolean;
        canCreate: boolean;
      }>;
      /** Queries the host package battery optimization exemption on Android. */
      isAndroidBatteryOptimizationExempt?(): Promise<boolean>;
      /** Electromux Android main process. Omit channelId for an app-level check. */
      checkAndroidNotificationDelivery?(channelId?: string): Promise<{
        permission: 'granted' | 'denied' | 'not-required';
        appEnabled: boolean;
        channel: 'unchecked' | 'missing' | 'blocked' | 'enabled';
        canPost: boolean;
      }>;
      /** Electromux Android main process. Queries the current UID without prompting. */
      checkAndroidPermissions?(names: readonly string[]): Promise<{
        missing: string[];
        permissions: Array<{ name: string; declared: boolean; status: 'granted' | 'denied' | 'unknown' }>;
      }>;
    }
    interface MenuItemConstructorOptions {
      /** Constructor-time Android styling. The existing MenuItem.id supplies the CSS ID. */
      presentationHints?: { classes?: string[]; style?: Record<string, string> };
    }
    interface OpenDialogOptions {
      presentationHints?: ElectromuxPickerPresentationHints & { android?: { picker: 'document' } };
    }
    interface SaveDialogOptions {
      presentationHints?: ElectromuxPickerPresentationHints & { android?: { picker: 'document' } };
    }
    interface ElectromuxPickerPresentationHints {
      id?: string;
      classes?: string[];
      style?: Record<string, string>;
      parts?: Partial<Record<'title' | 'navigation' | 'path' | 'filename' | 'status' | 'list' | 'row' | 'hidden' | 'actions' | 'home' | 'shared' | 'up' | 'path-toggle' | 'navigate' | 'cancel' | 'accept' | 'filter' | 'filter-panel' | 'filter-row', {
        id?: string;
        classes?: string[];
        style?: Record<string, string>;
      }>>;
    }
    interface MessageBoxOptions {
      presentationHints?: {
        id?: string;
        classes?: string[];
        /** Supported native CSS declaration strings; see NATIVE_STYLING_FOUNDATION.md. */
        style?: Record<string, string>;
        parts?: Partial<Record<'title' | 'message' | 'detail' | 'checkbox' | 'content' | 'actions', {
          id?: string;
          classes?: string[];
          style?: Record<string, string>;
        }>>;
        buttons?: Array<{
          id?: string;
          classes?: string[];
          style?: Record<string, string>;
        }>;
      };
    }
  }
}
